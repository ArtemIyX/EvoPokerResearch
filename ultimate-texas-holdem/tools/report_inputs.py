"""Validate and load the exact CSVs and paired simulation JSON/CSV exports."""

import csv
from dataclasses import dataclass, replace
from decimal import Decimal, InvalidOperation
import hashlib
import json
from math import comb
from pathlib import Path
import re
import struct
from typing import Dict, Union


RULESET = "evolution-ultimate-texas-holdem-v2.7.4"
POLICIES = ("optimal", "wait_flop", "wait_river")
RANKS = ("high_card", "pair", "two_pair", "trips", "straight", "flush", "full_house",
         "quads", "straight_flush", "royal_flush")
DEFAULT_ROUNDS = (10_000, 1_000_000, 10_000_000)
FULL_DEALS = comb(52, 2) * comb(50, 5) * comb(45, 2) * comb(5, 3)
PARTITIONS = 1755
POLICY_NAMES = dict(zip(("Optimal", "Wait until flop", "Wait until river"), POLICIES))
OUTCOMES = ("fold", "win", "loss", "tie")
WAGERS = ("ante", "blind", "play")
PAIRED = ((0, 1), (0, 2), (1, 2))
SIM_METADATA = ("schema", "method", "rng", "ruleset", "revision", "exact_configuration",
                "exact_deals", "rounds", "seed", "workers")
REVISION = re.compile(r"(?:[a-f0-9]{7,40}|unknown)")
CONFIG = re.compile(r"full52/canonical-flop-colex/check-fold-small-ties/stakes-half-ante/policy-v1/[a-f0-9]{64}")
SUMMARY_INTS = ("deals", "net_half_ante", "stake_half_ante")
SUMMARY_RATES = ("ev_per_ante", "edge_per_ante_percent", "edge_per_opening_percent", "edge_per_total_percent")
PREFLOP_CHOICES = ("check", "play_3x", "play_4x")
PREFLOP_OPTIONS = PREFLOP_CHOICES + ("wait_river",)
PREFLOP_ACTIONS = dict(zip(PREFLOP_CHOICES, ("Check", "Play 3x", "Play 4x")))
STREET_ACTIONS = {"preflop": ("check", "play_3x", "play_4x"),
                  "flop": ("check", "play_2x"), "river": ("fold", "play_1x")}
ACTION_KEYS = ("check", "fold", "play_1x", "play_2x", "play_3x", "play_4x")
Number = Union[int, Decimal]
Table = Dict[str, Dict[str, Number]]


class ReportInputError(ValueError):
    """The exported inputs cannot be compared consistently."""


@dataclass(frozen=True)
class ExactInputs:
    metadata: Dict[str, str]
    deals: int
    summary: Table
    outcomes: Dict[str, Dict[str, int]]
    qualified: Dict[str, Dict[str, int]]
    payoffs: Dict[str, Dict[int, int]]
    preflop: Dict[str, Dict[str, Union[str, Number]]]
    artifact_sha256: str
    hand_frequencies: Dict[str, int]
    hand_frequency_total: int


@dataclass(frozen=True)
class SimulationInputs:
    metadata: Dict[str, Union[str, int]]
    metrics: Table

    @property
    def rounds(self):
        return self.metadata["rounds"]


def require(condition, message):
    if not condition:
        raise ReportInputError(message)


def csv_rows(path, columns):
    with path.open(newline="", encoding="utf-8-sig") as file:
        reader = csv.DictReader(file, strict=True)
        require(reader.fieldnames == list(columns), f"{path}: unexpected CSV header")
        for row in reader:
            require(None not in row and None not in row.values(), f"{path}:{reader.line_num}: malformed row")
            yield row


def add_unique(target, key, value, source):
    require(key not in target, f"{source}: duplicate {key}")
    target[key] = value


def int_cell(value):
    try:
        return int(value)
    except (TypeError, ValueError) as error:
        raise ReportInputError(f"invalid integer cell {value!r}") from error


def decimal_cell(value):
    try:
        number = Decimal(value)
    except (InvalidOperation, TypeError) as error:
        raise ReportInputError(f"invalid numeric cell {value!r}") from error
    require(number.is_finite(), f"nonfinite numeric cell {value!r}")
    return number


def unsigned(value):
    number = int_cell(value)
    require(number >= 0, f"negative count {number}")
    return number


def near(value, expected, label):
    # CSV and JSON pairs must agree exactly. Derived quantities were printed
    # from doubles and can differ slightly from integer-derived decimals.
    expected = Decimal(expected)
    tolerance = max(Decimal("1e-14"), abs(expected) * Decimal("5e-15"))
    require(abs(value - expected) <= tolerance, f"{label} does not match the underlying counts")


def policy_name(label):
    require(label in POLICY_NAMES, f"unknown exact policy {label!r}")
    return POLICY_NAMES[label]


def read_metadata(directory):
    path = directory / "exact-metadata.txt"
    metadata = {}
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        key, separator, value = line.partition("=")
        require(separator and key and value, f"{path}: malformed metadata row")
        add_unique(metadata, key, value, path)
    required = {"ruleset", "configuration", "report_revision", "canonical_partitions", "concrete_flops", "deals"}
    require(required == metadata.keys(), f"{path}: unexpected exact metadata fields")
    require(metadata["ruleset"] == RULESET, f"{path}: incompatible ruleset")
    require(CONFIG.fullmatch(metadata["configuration"]), f"{path}: incompatible configuration")
    require(REVISION.fullmatch(metadata["report_revision"]), f"{path}: invalid revision")
    require((unsigned(metadata["canonical_partitions"]), unsigned(metadata["concrete_flops"]),
             unsigned(metadata["deals"])) == (PARTITIONS, comb(52, 3), FULL_DEALS),
            f"{path}: incomplete exact coverage")
    return metadata


def verify_checkpoint(data: bytes, configuration: str, partition: int, label):
    """Validate the versioned exact checkpoint envelope and its stored FNV-1a checksum."""
    prefix = b"uth-exact-checkpoint-v1\n" + RULESET.encode("ascii")
    config = configuration.encode("ascii")
    words = struct.Struct("<4Q")
    start = len(prefix) + words.size
    require(data.startswith(prefix) and len(data) >= start, f"{label}: invalid checkpoint header")
    config_size, actual_partition, payload_size, expected = words.unpack_from(data, len(prefix))
    require(actual_partition == partition and config_size == len(config)
            and payload_size <= 64 * 1024 * 1024
            and start + config_size + payload_size == len(data),
            f"{label}: invalid checkpoint partition or length")
    end = start + config_size
    require(data[start:end] == config, f"{label}: checkpoint configuration mismatch")

    # Match exact_checkpoint.cpp, whose FNV-1a frame orders config length,
    # config bytes, partition ID, then payload. The length and ID are LE u64.
    checksum = 14695981039346656037
    frame = struct.pack("<Q", config_size) + config + struct.pack("<Q", partition)
    for part in (frame, memoryview(data)[end:]):
        for byte in part:
            checksum = ((checksum ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    require(checksum == expected, f"{label}: checkpoint checksum mismatch")


def checkpoint_digest(directory, configuration):
    """SHA-256 of (little-endian ID, byte length, checkpoint bytes) frames."""
    digest = hashlib.sha256()
    partitions = directory / "partitions"
    names = {path.name for path in partitions.glob("*.uth")}
    require(names == {f"{i}.uth" for i in range(PARTITIONS)}, f"{partitions}: checkpoint coverage differs")
    for partition in range(PARTITIONS):
        path = partitions / f"{partition}.uth"
        data = path.read_bytes()
        verify_checkpoint(data, configuration, partition, path)
        digest.update(struct.pack("<2Q", partition, len(data)))
        digest.update(data)
    return digest.hexdigest()


def read_summary(directory, deals):
    result = {}
    path = directory / "exact-summary.csv"
    for row in csv_rows(path, ("policy", *SUMMARY_INTS, *SUMMARY_RATES)):
        key = policy_name(row["policy"])
        fields = {name: int_cell(row[name]) for name in SUMMARY_INTS}
        fields.update({name: decimal_cell(row[name]) for name in SUMMARY_RATES})
        net, stake = fields["net_half_ante"], fields["stake_half_ante"]
        require(fields["deals"] == deals and 4 * deals <= stake <= 12 * deals,
                f"{path}: invalid deals or stakes for {key}")
        ev = Decimal(net) / (2 * deals)
        expected = (ev, -100 * ev, -50 * ev, Decimal(-100 * net) / stake)
        for name, value in zip(SUMMARY_RATES, expected):
            near(fields[name], value, f"{path}: {key} {name}")
        add_unique(result, key, fields, path)
    require(result.keys() == set(POLICIES), f"{path}: exact policy rows missing")
    return result


def read_outcomes_and_payoffs(directory, summary, deals):
    outcomes, qualified, payoffs = ({key: {} for key in POLICIES} for _ in range(3))
    outcome_path = directory / "exact-outcomes.csv"
    for row in csv_rows(outcome_path, ("policy", "outcome", "count", "dealer_qualified")):
        key, outcome = policy_name(row["policy"]), row["outcome"].lower()
        count, qualifies = unsigned(row["count"]), unsigned(row["dealer_qualified"])
        require(outcome in OUTCOMES and qualifies <= count, f"{outcome_path}: invalid outcome totals")
        add_unique(outcomes[key], outcome, count, outcome_path)
        qualified[key][outcome] = qualifies
    payoff_path = directory / "exact-payoffs.csv"
    for row in csv_rows(payoff_path, ("policy", "payoff_half_ante", "count")):
        add_unique(payoffs[policy_name(row["policy"])], int_cell(row["payoff_half_ante"]),
                   unsigned(row["count"]), payoff_path)
    for key in POLICIES:
        outcome, bins = outcomes[key], payoffs[key]
        require(outcome.keys() == set(OUTCOMES) and sum(outcome.values()) == deals,
                f"{outcome_path}: outcome totals do not reconcile for {key}")
        verify_payoff_totals(bins, deals, summary[key]["net_half_ante"], outcome, f"{payoff_path}: {key}")
    return outcomes, qualified, payoffs


def verify_payoff_totals(bins, deals, net, outcomes, label):
    require(all(-12 <= payoff <= 1010 and count > 0 for payoff, count in bins.items())
            and sum(bins.values()) == deals and sum(payoff * count for payoff, count in bins.items()) == net,
            f"{label}: payout totals do not reconcile")
    require(sum(count for payoff, count in bins.items() if payoff > 0) == outcomes["win"]
            and bins.get(0, 0) == outcomes["tie"], f"{label}: win or tie payout count differs")


def read_preflop(directory, deals, summary):
    path = directory / "preflop.csv"
    actions = ("class", "weight", "deals", "action")
    integers = tuple(option + "_net" for option in PREFLOP_OPTIONS)
    rates = tuple(option + "_ev" for option in PREFLOP_OPTIONS) + ("best_minus_next_ev",)
    result = {}
    numerators = dict.fromkeys(POLICIES, 0)
    ranks = "23456789TJQKA"
    weights = {rank + rank: 6 for rank in ranks}
    for i, high in enumerate(ranks):
        for low in ranks[:i]:
            weights[high + low + "s"] = 4
            weights[high + low + "o"] = 12

    for row in csv_rows(path, (*actions, *integers, *rates)):
        name = row["class"]
        fields = {"class": name, "action": row["action"]}
        fields.update({key: int_cell(row[key]) for key in ("deals", "weight", *integers)})
        fields.update({key: decimal_cell(row[key]) for key in rates})
        count = fields["deals"]
        require(name in weights and fields["weight"] == weights[name]
                and count == deals // comb(52, 2) * weights[name], f"{path}: invalid class coverage for {name}")
        choice = max(PREFLOP_CHOICES, key=lambda option: fields[option + "_net"])
        require(fields["action"] == PREFLOP_ACTIONS[choice], f"{path}: incorrect best action for {name}")
        for option in PREFLOP_OPTIONS:
            near(fields[option + "_ev"], Decimal(fields[option + "_net"]) / (2 * count), f"{path}: {name} {option}")
        first, second, _ = sorted((fields[option + "_net"] for option in PREFLOP_CHOICES), reverse=True)
        near(fields["best_minus_next_ev"], Decimal(first - second) / (2 * count), f"{path}: {name} EV gap")
        numerators["optimal"] += first
        numerators["wait_flop"] += fields["check_net"]
        numerators["wait_river"] += fields["wait_river_net"]
        add_unique(result, name, fields, path)
    require(result.keys() == weights.keys() and sum(row["deals"] for row in result.values()) == deals,
            f"{path}: incomplete preflop class coverage")
    require(all(numerators[key] == summary[key]["net_half_ante"] for key in POLICIES),
            f"{path}: preflop and policy net totals differ")
    return result


def read_frequencies(directory):
    path = directory / "exact-hand-frequencies.csv"
    denominator = comb(52, 7)
    result = {}
    for row in csv_rows(path, ("schema", "ruleset", "method", "rank", "count", "total")):
        require((row["schema"], row["ruleset"], row["method"], unsigned(row["total"]))
                == ("1", RULESET, "enumerated_seven_card", denominator), f"{path}: incompatible frequencies")
        add_unique(result, row["rank"], unsigned(row["count"]), path)
    require(result.keys() == set(RANKS) and sum(result.values()) == denominator,
            f"{path}: exact final ranks do not reconcile")
    return result, denominator


def read_exact_tables(directory):
    metadata = read_metadata(directory)
    deals = unsigned(metadata["deals"])
    summary = read_summary(directory, deals)
    outcomes, qualified, payoffs = read_outcomes_and_payoffs(directory, summary, deals)
    preflop = read_preflop(directory, deals, summary)
    frequencies, frequency_total = read_frequencies(directory)
    return ExactInputs(metadata, deals, summary, outcomes, qualified, payoffs, preflop, "",
                       frequencies, frequency_total)


def load_exact(directory):
    directory = Path(directory)
    exact = read_exact_tables(directory)
    return replace(exact, artifact_sha256=checkpoint_digest(directory, exact.metadata["configuration"]))


def json_object(pairs):
    result = {}
    for key, value in pairs:
        add_unique(result, key, value, "simulation JSON")
    return result


def read_simulation_pair(directory, rounds):
    base = Path(directory) / f"simulation-{rounds}"
    document = json.loads(base.with_suffix(".json").read_text(encoding="utf-8-sig"),
                          parse_float=Decimal, parse_constant=decimal_cell, object_pairs_hook=json_object)
    require(isinstance(document, dict) and document.keys() == {*SIM_METADATA, "metrics"}
            and isinstance(document["metrics"], list), f"{base}: unexpected JSON schema")
    metadata = {name: document[name] for name in SIM_METADATA}
    for name in ("schema", "exact_deals", "rounds", "seed", "workers"):
        require(type(metadata[name]) is int, f"{base}: invalid {name}")
    for name in set(SIM_METADATA) - {"schema", "exact_deals", "rounds", "seed", "workers"}:
        require(isinstance(metadata[name], str), f"{base}: invalid {name}")
    require((metadata["schema"], metadata["method"], metadata["rng"], metadata["ruleset"])
            == (1, "seeded_monte_carlo", "mt19937_64_partial_fisher_yates", RULESET)
            and metadata["rounds"] == rounds > 0 and 0 <= metadata["seed"] < 2**64
            and 1 <= metadata["workers"] <= 64 and REVISION.fullmatch(metadata["revision"]),
            f"{base}: incompatible simulation metadata")

    json_metrics = {}
    for row in document["metrics"]:
        require(isinstance(row, dict) and row.keys() == {"scope", "metric", "value"}
                and isinstance(row["scope"], str) and isinstance(row["metric"], str)
                and type(row["value"]) in (int, Decimal) and Decimal(row["value"]).is_finite(),
                f"{base}: invalid JSON metric")
        add_unique(json_metrics, (row["scope"], row["metric"]), row["value"], base.with_suffix(".json"))
    csv_metrics = {}
    for row in csv_rows(base.with_suffix(".csv"), (*SIM_METADATA, "scope", "metric", "value")):
        require(all(row[key] == str(metadata[key]) for key in SIM_METADATA), f"{base}: JSON/CSV metadata mismatch")
        add_unique(csv_metrics, (row["scope"], row["metric"]), decimal_cell(row["value"]), base.with_suffix(".csv"))
    require(csv_metrics.keys() == json_metrics.keys(), f"{base}: JSON/CSV metric keys differ")
    for key, value in json_metrics.items():
        require(value == csv_metrics[key], f"{base}: JSON/CSV metric mismatch for {'/'.join(key)}")
    metrics = {}
    for (scope, metric), value in json_metrics.items():
        metrics.setdefault(scope, {})[metric] = value
    return SimulationInputs(metadata, metrics)


def metric_count(metrics, key, signed=False):
    value = metrics.get(key)
    require(type(value) is int and (signed or value >= 0), f"missing or invalid integer metric {key}")
    return value


def verify_simulation_policy(row, policy, rounds, exact):
    net = metric_count(row, "net_half_ante", signed=True)
    stake = metric_count(row, "stake_half_ante")
    exact_row = exact.summary[policy]
    for key in ("net_half_ante", "stake_half_ante"):
        require(metric_count(row, "exact_" + key, signed=True) == exact_row[key],
                f"{policy}: simulation and exact {key} differ")
    require(sum(metric_count(row, f"{wager}_net_half_ante", signed=True) for wager in WAGERS) == net
            and sum(metric_count(row, f"{wager}_stake_half_ante") for wager in WAGERS) == stake
            and all(metric_count(row, f"{wager}_stake_half_ante") == 2 * rounds for wager in WAGERS[:2]),
            f"{policy}: simulated wager totals do not reconcile")
    outcomes = {key: metric_count(row, f"{key}_count") for key in OUTCOMES}
    showdown = rounds - outcomes["fold"]
    require(sum(outcomes.values()) == rounds and metric_count(row, "showdown_count") == showdown
            and all(metric_count(row, f"showdown_{key}_count") == outcomes[key] for key in OUTCOMES[1:])
            and sum(metric_count(row, f"showdown_rank_{key}_count") for key in RANKS) == showdown,
            f"{policy}: simulated outcomes and showdown totals do not reconcile")
    require(all(metric_count(row, f"dealer_qualified_{key}_count") <= count for key, count in outcomes.items()),
            f"{policy}: dealer qualification counts exceed outcomes")
    expected = rounds
    actions = {}
    for street, legal in STREET_ACTIONS.items():
        counts = {action: metric_count(row, f"{street}_{action}_count") for action in ACTION_KEYS}
        require(metric_count(row, f"{street}_decision_count") == sum(counts.values()) == expected
                and all(count == 0 for action, count in counts.items() if action not in legal),
                f"{policy}: {street} action counts do not reconcile")
        actions[street] = counts
        expected = counts["check"]
    play_ante = (3 * actions["preflop"]["play_3x"] + 4 * actions["preflop"]["play_4x"]
                 + 2 * actions["flop"]["play_2x"] + actions["river"]["play_1x"])
    require(2 * play_ante == metric_count(row, "play_stake_half_ante")
            and actions["river"]["fold"] == outcomes["fold"]
            and (policy == "optimal" or actions["preflop"]["check"] == rounds)
            and (policy != "wait_river" or actions["flop"]["check"] == rounds),
            f"{policy}: wager totals or forced-wait actions differ")

    bins = {int(match[1]): metric_count(row, key)
            for key in row if (match := re.fullmatch(r"payoff_half_ante_(-?\d+)_count", key))}
    verify_payoff_totals(bins, rounds, net, outcomes, policy)
    require(sum(payoff * payoff * count for payoff, count in bins.items())
            == metric_count(row, "net_squared_half_ante"), f"{policy}: squared payouts differ")
    require(metric_count(row, "positive_round_count") == outcomes["win"]
            and metric_count(row, "negative_round_count") == outcomes["fold"] + outcomes["loss"]
            and metric_count(row, "zero_round_count") == outcomes["tie"],
            f"{policy}: round net signs differ from outcomes")
    ev = Decimal(net) / (2 * rounds)
    exact_ev = Decimal(exact_row["net_half_ante"]) / (2 * exact.deals)
    for prefix, reference_ev, reference_net, reference_stake in (
            ("", ev, net, stake),
            ("exact_", exact_ev, exact_row["net_half_ante"], exact_row["stake_half_ante"])):
        for name, value in (("ev_per_ante", reference_ev), ("edge_per_ante", -reference_ev),
                            ("edge_per_opening_stake", -reference_ev / 2),
                            ("edge_per_total_stake", Decimal(-reference_net) / reference_stake)):
            metric = prefix + name
            require(metric in row, f"{policy}: missing metric {metric}")
            near(row[metric], value, f"{policy}: {metric}")
    return net


def load_simulation(directory, rounds, exact):
    run = read_simulation_pair(directory, rounds)
    require(run.metadata["exact_deals"] == exact.deals
            and run.metadata["ruleset"] == exact.metadata["ruleset"]
            and run.metadata["exact_configuration"] == exact.metadata["configuration"],
            f"simulation-{rounds}: exact ruleset, configuration or deal count mismatch")
    paired_scopes = tuple(f"{POLICIES[first]}_minus_{POLICIES[second]}" for first, second in PAIRED)
    require(run.metrics.keys() == {"all_deals", *POLICIES, *paired_scopes},
            f"simulation-{rounds}: unexpected policy scopes")
    counts = run.metrics["all_deals"]
    require(sum(metric_count(counts, f"final_rank_{key}_count") for key in RANKS) == rounds,
            f"simulation-{rounds}: final rank totals differ from deal count")
    net = {policy: verify_simulation_policy(run.metrics[policy], policy, rounds, exact) for policy in POLICIES}
    for scope, (first, second) in zip(paired_scopes, PAIRED):
        row = run.metrics[scope]
        require(metric_count(row, "paired_net_half_ante", signed=True)
                == net[POLICIES[first]] - net[POLICIES[second]], f"{scope}: paired net differs")
    return run


def load_report_inputs(exact_dir, simulation_dir, rounds=DEFAULT_ROUNDS):
    exact_dir = Path(exact_dir)
    exact = read_exact_tables(exact_dir)
    rounds = tuple(rounds)
    require(rounds and len(rounds) == len(set(rounds)), "report needs distinct simulation round counts")
    runs = [load_simulation(simulation_dir, count, exact) for count in sorted(rounds)]
    require(len({(run.metadata["seed"], run.metadata["revision"]) for run in runs}) == 1,
            "simulation runs must share seed and revision")
    digest = checkpoint_digest(exact_dir, exact.metadata["configuration"])
    return replace(exact, artifact_sha256=digest), runs
