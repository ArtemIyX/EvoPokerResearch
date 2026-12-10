"""Validate and summarize exact and seeded Texas Hold'em Bonus Poker exports."""
import argparse
import csv
import json
from math import comb, isclose, sqrt
from pathlib import Path


SCHEMA = 1
RULESET = "evolution-texas-holdem-bonus-poker-v2.7.4-main"
STREAM = "mt19937_64/rejection/partial-fisher-yates/v1"
FULL_DEALS = 55_627_620_048_000
HOLE_DEALS = 41_951_448_000
POLICIES = ("optimal", "force-flop-check", "force-turn-check", "force-both-check")
VARIANTS = ("reoptimized", "frozen")
CATEGORIES = ("High card", "Pair", "Two pair", "Three of a kind", "Straight", "Flush",
              "Full house", "Four of a kind", "Straight flush", "Royal flush")
FIVE_OF_SEVEN = (23_294_460, 58_627_800, 31_433_400, 6_461_620, 6_180_020, 4_047_644,
                 3_473_184, 224_848, 37_260, 4_324)
RANKS = "23456789TJQKA"
HANDS = {a + b + suffix
         for i, a in enumerate(RANKS)
         for j, b in enumerate(RANKS[:i + 1])
         for suffix in (("",) if i == j else ("s", "o"))}
WAGERS = ("Ante", "Preflop 2×", "Flop 1×", "Turn 1×")
Z = 1.959963984540054


def require(condition, message):
    if not condition:
        raise ValueError(message)


def document(path):
    data = json.loads(path.read_text(encoding="utf-8"))
    require(data["schema"] == SCHEMA and data["ruleset"] == RULESET, f"Incompatible export: {path}")
    require(tuple(data["policies"]) == POLICIES, f"Missing or reordered policies: {path}")
    require(len(data["all_ranks"]) == len(CATEGORIES) and sum(data["all_ranks"]) == data["rounds"],
            f"Bad all-dealt frequency totals: {path}")
    return data


def totals_sanity(row, rounds):
    require(row["rounds"] == rounds and sum(row["outcomes"]) == rounds == sum(row["payoffs"]),
            "Outcome or payoff count mismatch")
    require(row["stake"] == sum(row["wager_stakes"]) and row["wager_stakes"][0] == rounds,
            "Wagered stake mismatch")
    folds, wins, losses, ties = row["outcomes"]
    showdown = wins + losses + ties
    require(row["wager_stakes"][1] == 2 * showdown
            and all(0 <= count <= showdown for count in row["wager_stakes"][2:]),
            "Invalid action counts")
    require(sum(row["showdown_ranks"]) == showdown and sum(row["payoffs"][6:]) == wins
            and sum(row["payoffs"][:5]) == losses + folds and row["payoffs"][5] == ties,
            "Showdown and payoff counts do not agree")
    require(row["net"] == sum(row["wager_nets"])
            == sum((index - 5) * count for index, count in enumerate(row["payoffs"])),
            "Profit reconciliation failed")


def validate_exact(exact, hands):
    require(exact["full"] and exact["rounds"] == FULL_DEALS and exact["canonical_flops"] == 1755
            and exact["concrete_flops"] == comb(52, 3), "Expected full exact coverage")
    for computed, expected in zip(exact["all_ranks"], FIVE_OF_SEVEN, strict=True):
        require(computed * comb(52, 7) == expected * FULL_DEALS, "Exact hand frequency mismatch")

    for variant in VARIANTS:
        values = [exact["policies"][policy][variant] for policy in POLICIES]
        for index, value in enumerate(values):
            totals_sanity(value, FULL_DEALS)
            require(not (index & 1 and value["wager_stakes"][2]), "Forced flop check placed a bet")
            require(not (index & 2 and value["wager_stakes"][3]), "Forced turn check placed a bet")
        a, b, c, d = (item["net"] for item in values)
        require(a >= b >= d and a >= c >= d, "Exact policy inclusion failed")

    by_key = {(row["hand"], row["policy"]): row for row in hands}
    keys = {(hand, policy) for hand in HANDS for policy in POLICIES}
    require(by_key.keys() == keys and len(hands) == len(keys), "Incomplete 169-class policy")
    aggregate = dict.fromkeys(POLICIES, 0)
    aggregate_frozen = dict.fromkeys(POLICIES, 0)
    for (hand, policy), row in by_key.items():
        weight = 6 if len(hand) == 2 else 4 if hand[-1] == "s" else 12
        require(int(row["rounds"]) == weight * HOLE_DEALS, f"Wrong deal weight for {hand}")
        require(int(row["fold_net"]) == -int(row["rounds"]), f"Wrong fold net for {hand}")
        best = "continue" if int(row["continue_net"]) > int(row["fold_net"]) else "fold"
        require(row["action"] == best, f"Wrong preflop decision for {hand}")
        aggregate[policy] += int(row[f"{best}_net"])
        optimal = by_key[(hand, POLICIES[0])]["action"]
        aggregate_frozen[policy] += int(row[f"{optimal}_net"])
    for policy in POLICIES:
        require(aggregate[policy] == exact["policies"][policy]["reoptimized"]["net"]
                and aggregate_frozen[policy] == exact["policies"][policy]["frozen"]["net"],
                "Exact policy totals differ from the 169-class table")


def interval(mean, squared_errors, count, scale=1):
    margin = Z * sqrt(max(0, squared_errors) / count / (count - 1)) / scale if count > 1 else 0
    return (mean, mean - margin, mean + margin)


def validate_simulation(sim):
    rounds = sim["rounds"]
    require(rounds >= 1 and sim["workers"] == 1 and sim["stream"] == STREAM, "Unexpected simulation")
    optimal_net = sim["policies"][POLICIES[0]]["reoptimized"]["totals"]["net"]
    for index, policy in enumerate(POLICIES):
        for variant in VARIANTS:
            row = sim["policies"][policy][variant]
            totals = row["totals"]
            totals_sanity(totals, rounds)
            require(not (index & 1 and totals["wager_stakes"][2]), "Simulated forced flop bet")
            require(not (index & 2 and totals["wager_stakes"][3]), "Simulated forced turn bet")
            require(row["net_squared"] == sum((c - 5) ** 2 * n for c, n in enumerate(totals["payoffs"])),
                    "Squared payoff moment mismatch")
            net, stake = totals["net"], totals["stake"]
            mean, ratio = net / rounds, net / stake
            ev = interval(mean, row["net_squared"] - mean * net, rounds)
            ratio_errors = row["net_squared"] - 2 * ratio * row["net_stake"] + ratio**2 * row["stake_squared"]
            edge = interval(-ratio, ratio_errors, rounds, stake / rounds)
            paired_mean = (optimal_net - net) / rounds
            paired = interval(paired_mean, row["paired_net_squared"] - paired_mean * (optimal_net - net), rounds)
            for key, expected in (("ev", ev), ("ante_edge", (-ev[0], -ev[2], -ev[1])),
                                  ("total_wager_edge", edge), ("optimal_minus_policy_ev", paired)):
                require(all(isclose(a, b, rel_tol=1e-10, abs_tol=1e-12)
                            for a, b in zip(row[key], expected, strict=True)), f"Invalid {key} CI")


def percent(value, places=4):
    return f"{100 * value:.{places}f}%"


def bounds(ci, display):
    return f"[{display(ci[1])}, {display(ci[2])}]"


def decimal(value):
    return f"{value:+.6f}"


def markdown_table(columns, rows):
    return "\n".join(["| " + " | ".join(columns) + " |", "| " + " | ".join(["---"] * len(columns)) + " |",
                      *("| " + " | ".join(map(str, row)) + " |" for row in rows)])


def metrics(row):
    rounds = row["rounds"]
    folds, wins, losses, ties = row["outcomes"]
    played = rounds - folds
    return {
        "ev": row["net"] / rounds,
        "ante_edge": -row["net"] / rounds,
        "total_wager_edge": -row["net"] / row["stake"],
        "mean_wager": row["stake"] / rounds,
        "fold_rate": folds / rounds,
        "net_positive_rate": wins / rounds,
        "net_zero_rate": ties / rounds,
        "net_negative_rate": (folds + losses) / rounds,
        "showdown_win_rate": wins / played if played else 0,
        "showdown_tie_rate": ties / played if played else 0,
        "showdown_loss_rate": losses / played if played else 0,
        "flop_bet_rate": row["wager_stakes"][2] / played if played else 0,
        "turn_bet_rate": row["wager_stakes"][3] / played if played else 0,
    }


def table_rows(exact, simulations):
    for policy in POLICIES:
        for variant in VARIANTS:
            row = exact["policies"][policy][variant]
            yield {"schema": SCHEMA, "ruleset": RULESET, "source": "exact",
                   "seed": "", "policy": policy, "preflop": variant, "rounds": row["rounds"],
                   "net": row["net"], "stake": row["stake"], **metrics(row),
                   **{f"{name}_{bound}": "" for name in ("ev", "ante_edge", "total_wager_edge", "paired")
                      for bound in ("low", "high")}}
            for sim in simulations:
                summary = sim["policies"][policy][variant]
                row = summary["totals"]
                cis = {name: summary[name] for name in ("ev", "ante_edge", "total_wager_edge")}
                cis["paired"] = summary["optimal_minus_policy_ev"]
                yield {"schema": SCHEMA, "ruleset": RULESET, "source": "simulation",
                       "seed": sim["seed"], "policy": policy, "preflop": variant, "rounds": sim["rounds"],
                       "net": row["net"], "stake": row["stake"], **metrics(row),
                       **{f"{name}_{bound}": ci[index] for name, ci in cis.items()
                          for index, bound in ((1, "low"), (2, "high"))}}


def frequency_rows(exact, simulations):
    for source, data in [("exact", exact), *(("simulation", item) for item in simulations)]:
        for category, name in enumerate(CATEGORIES):
            yield {"schema": SCHEMA, "ruleset": RULESET, "source": source, "seed": data.get("seed", ""),
                   "sample": data["rounds"], "denominator": "all-dealt", "policy": "",
                   "preflop": "", "category": name, "count": data["all_ranks"][category],
                   "rounds": data["rounds"], "rate": data["all_ranks"][category] / data["rounds"]}
            for policy in POLICIES:
                for variant in VARIANTS:
                    row = data["policies"][policy][variant]
                    totals = row if source == "exact" else row["totals"]
                    count = totals["showdown_ranks"][category]
                    rounds = sum(totals["showdown_ranks"])
                    yield {"schema": SCHEMA, "ruleset": RULESET, "source": source, "seed": data.get("seed", ""),
                           "sample": data["rounds"], "denominator": "showdown", "policy": policy,
                           "preflop": variant, "category": name, "count": count, "rounds": rounds,
                           "rate": count / rounds if rounds else 0}


def write_csv(path, rows):
    rows = iter(rows)
    first = next(rows)
    with path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=first.keys(), lineterminator="\n")
        writer.writeheader()
        writer.writerow(first)
        writer.writerows(rows)


def report(exact, hands, simulations):
    optimal = exact["policies"][POLICIES[0]]["reoptimized"]
    sampled = simulations[-1]
    sampled_optimal = sampled["policies"][POLICIES[0]]["reoptimized"]["totals"]
    observed = metrics(sampled_optimal)
    expected = metrics(optimal)
    main_rows = [("Exact", f'{optimal["rounds"]:,}', decimal(expected["ev"]),
                  percent(expected["ante_edge"]), percent(expected["total_wager_edge"]), "—", "—", "—")]
    for sim in simulations:
        row = sim["policies"][POLICIES[0]]["reoptimized"]
        main_rows.append(("Seeded simulation", f'{sim["rounds"]:,}', decimal(row["ev"][0]),
                          percent(row["ante_edge"][0]), percent(row["total_wager_edge"][0]),
                          bounds(row["ev"], decimal), bounds(row["ante_edge"], percent),
                          bounds(row["total_wager_edge"], percent)))

    with_checks, sample_comparison, deviations = [], [], []
    hands_by_name = {(row["hand"], row["policy"]): row for row in hands}
    for policy in POLICIES:
        changed = sum(hands_by_name[(hand, policy)]["action"] !=
                      hands_by_name[(hand, POLICIES[0])]["action"] for hand in HANDS)
        for variant in VARIANTS:
            if policy == POLICIES[0] and variant == "frozen":
                continue
            row = exact["policies"][policy][variant]
            rates = metrics(row)
            delta = expected["ev"] - rates["ev"]
            sampled_row = sampled["policies"][policy][variant]
            with_checks.append((policy, variant, decimal(rates["ev"]), percent(rates["ante_edge"]),
                                percent(rates["total_wager_edge"]), decimal(delta),
                                changed if variant == "reoptimized" else 0,
                                bounds(sampled_row["optimal_minus_policy_ev"], decimal)))
            for sim in simulations:
                summary = sim["policies"][policy][variant]
                sample_comparison.append((policy, variant, f'{sim["rounds"]:,}', decimal(summary["ev"][0]),
                                          decimal(summary["ev"][0] - rates["ev"]),
                                          percent(summary["ante_edge"][0]),
                                          percent(summary["total_wager_edge"][0])))
                for key in ("ev", "total_wager_edge", "optimal_minus_policy_ev"):
                    reference = delta if key == "optimal_minus_policy_ev" else rates[key]
                    if not summary[key][1] <= reference <= summary[key][2]:
                        deviations.append(f'- {sim["rounds"]:,} rounds, {policy}, {variant}, `{key}`')

    hand_rows = []
    for name in ("32o", "72o", "K2o", "A2o", "AKo", "AKs", "AA"):
        hand = hands_by_name[(name, POLICIES[0])]
        ev = int(hand["continue_net"]) / int(hand["rounds"])
        hand_rows.append((name, decimal(ev), decimal(ev + 1), hand["action"]))

    category_rows = []
    for index, name in enumerate(CATEGORIES):
        category_rows.append((name, percent(exact["all_ranks"][index] / FULL_DEALS, 6),
                              percent(sampled["all_ranks"][index] / sampled["rounds"], 6),
                              percent(optimal["showdown_ranks"][index] / sum(optimal["showdown_ranks"]), 6),
                              percent(sampled_optimal["showdown_ranks"][index] /
                                      sum(sampled_optimal["showdown_ranks"]), 6)))

    metric_rows = []
    for key in ("fold_rate", "net_positive_rate", "net_zero_rate", "net_negative_rate",
                "showdown_win_rate", "showdown_tie_rate", "showdown_loss_rate", "flop_bet_rate", "turn_bet_rate"):
        metric_rows.append((key.replace("_", " ").capitalize(), percent(expected[key]), percent(observed[key])))
    metric_rows.append(("Mean amount wagered", f'{expected["mean_wager"]:.6f}', f'{observed["mean_wager"]:.6f}'))

    sections = [
        "# Texas Hold’em Bonus Poker research report",
        f"Ruleset `{RULESET}`. Exact coverage includes all **{FULL_DEALS:,}** weighted deals. "
        f"The simulations use one worker and seed **{sampled['seed']}** with a common deal stream per run. "
        "The runs restart from that seed and share their initial deals.",
        "## Expected value and house edge",
        "EV is net profit per round in units of one Ante. Ante edge is minus that EV as a percentage. "
        "Total-wager edge divides the loss by all units posted, including refunded wagers. "
        "The published benchmarks implied by Evolution's rounded RTP values are 2.04% and 0.53%. "
        "[Evolution published RTP](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=118)",
        markdown_table(("Source", "Rounds", "EV", "Ante edge", "Total-wager edge", "EV 95% CI",
                        "Ante edge 95% CI", "Total-wager edge 95% CI"), main_rows),
        "## How much the optional bets are worth",
        "Reoptimized policies recompute the preflop choice for each restriction. Frozen policies keep the "
        f"optimal policy's preflop choice. The last column estimates the EV difference on matched "
        f"deals from the {sampled['rounds']:,}-round run.",
        markdown_table(("Policy", "Preflop", "Exact EV", "Ante edge", "Total-wager edge", "EV lost",
                        "Preflop classes changed", "Paired 95% CI"), with_checks),
        markdown_table(("Policy", "Preflop", "Simulated rounds", "Simulated EV", "EV minus exact",
                        "Ante edge", "Total-wager edge"), sample_comparison),
        "### Interval checks",
        "Pointwise normal intervals use per-round profits, ratio residuals for the total-wager edge, and "
        "per-deal differences for paired contrasts. A single nominal 95% interval can miss by sampling variation. "
        "The intervals across sample sizes and policies are correlated.",
        "\n".join(deviations) if deviations else "All checked intervals included their exact reference.",
        "## Outcome and action rates",
        "Fold and profit-sign rates use all deals. Showdown rates and optional bet rates use only hands "
        "that continued preflop. Both optional decisions are reached on every continued hand.",
        markdown_table(("Metric", "Exact", f"{sampled['rounds']:,} rounds"), metric_rows),
        "## Best-five hand frequencies",
        "All-dealt frequencies complete folded hands hypothetically. Showdown frequencies describe only "
        "the player hands that actually continued under the optimal policy.",
        markdown_table(("Player rank", "Exact all-dealt", "Simulated all-dealt", "Exact showdown",
                        "Simulated showdown"), category_rows),
        "## Wager contributions",
        "Each entry divides the wager's total net result by all rounds, including rounds without that wager.",
        markdown_table(("Wager", "Exact EV", "Simulated EV"),
                       [(name, decimal(optimal["wager_nets"][i] / FULL_DEALS),
                         decimal(sampled_optimal["wager_nets"][i] / sampled["rounds"]))
                        for i, name in enumerate(WAGERS)]),
        "## Preflop decision examples",
        "Folding yields −1 Ante unit. The margin is continuation EV minus fold EV. "
        "The 169-class export gives the exact comparison for each policy.",
        markdown_table(("Hand", "Continue EV", "Margin over fold", "Optimal action"), hand_rows),
        "## Data",
        "\n".join([
            "- [Exact counts and payoff histograms](data/exact.json)",
            *(f'- [Seeded {sim["rounds"]:,}-round run](data/simulation-{sim["rounds"]}.json)' for sim in simulations),
            "- [Policy comparisons CSV](data/policies.csv)",
            "- [Hand-frequency CSV](data/hand-frequencies.csv)",
            "- [169 starting-hand classes CSV](data/hands.csv)",
        ]),
    ]
    return "\n\n".join(sections) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exact", type=Path, required=True)
    parser.add_argument("--hands", type=Path, required=True)
    parser.add_argument("--simulation", type=Path, action="append", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    exact = document(args.exact)
    with args.hands.open(newline="", encoding="utf-8") as file:
        hands = list(csv.DictReader(file))
    validate_exact(exact, hands)
    simulations = sorted((document(path) for path in args.simulation), key=lambda item: item["rounds"])
    require(len({item["rounds"] for item in simulations}) == len(simulations), "Duplicate simulation size")
    require(len({item["seed"] for item in simulations}) == 1, "Expected one common seed")
    for simulation in simulations:
        validate_simulation(simulation)

    output = args.output
    data = output / "data"
    data.mkdir(parents=True, exist_ok=True)
    (data / "exact.json").write_text(json.dumps(exact, indent=2) + "\n", encoding="utf-8")
    for sim in simulations:
        (data / f'simulation-{sim["rounds"]}.json').write_text(json.dumps(sim, indent=2) + "\n", encoding="utf-8")
    write_csv(data / "hands.csv", hands)
    write_csv(data / "policies.csv", table_rows(exact, simulations))
    write_csv(data / "hand-frequencies.csv", frequency_rows(exact, simulations))
    (output / "report.md").write_text(report(exact, hands, simulations), encoding="utf-8")


if __name__ == "__main__":
    main()
