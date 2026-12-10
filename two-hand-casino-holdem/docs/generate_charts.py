"""Render joint-payoff, bankroll and frequency charts from the 10M simulation export."""

import argparse
import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
from matplotlib.colors import LogNorm
from matplotlib.ticker import FuncFormatter, PercentFormatter, StrMethodFormatter
import numpy as np


INK = "#172b47"
PAPER = "#f8fafd"
MUTED = "#495e77"
BLUE = "#326caa"
TEAL = "#087d70"
SCENARIOS = ("One hand, 2-unit Ante", "Two hands, 1 unit each")
CATEGORIES = ("High card", "Pair", "Two pair", "Trips", "Straight", "Flush",
              "Full house", "Quads", "Straight flush", "Royal flush")
START = 100
MINIMUM = 6
SESSIONS = ROUNDS = 10_000


def heading(fig, title, caption):
    fig.text(0.08, 0.92, title, fontsize=22, weight="bold", color=INK)
    fig.text(0.08, 0.865, caption, color=MUTED)


def save(fig, output, stem):
    fig.savefig(output / f"{stem}.png", dpi=160)
    plt.close(fig)


def signed(net):
    return f"{net:+d}".replace("-", "−") if net else "0"


def grid(payoffs, joint, output):
    total = int(joint.sum())
    values = np.ma.masked_equal(joint * 100 / total, 0)
    fig, axis = plt.subplots(figsize=(9.2, 7.5))
    fig.subplots_adjust(left=0.16, right=0.84, top=0.81, bottom=0.13)
    heading(fig, "One dealer, two correlated hands",
            "Joint net payoff by hand · two 1-unit Antes · 10 million rounds")
    colors = plt.get_cmap("BuGn").copy()
    colors.set_bad("#eef3f8")
    grid_image = axis.imshow(values, origin="lower", cmap=colors,
                             norm=LogNorm(vmin=float(values.min()), vmax=float(values.max())))
    spots = np.arange(payoffs.size)
    names = [signed(int(net)) for net in payoffs]
    axis.set_xticks(spots, names, fontsize=9)
    axis.set_yticks(spots, names, fontsize=9)
    axis.set_xlabel("Hand B net (units)")
    axis.set_ylabel("Hand A net (units)")
    colorbar = fig.colorbar(grid_image, ax=axis, shrink=0.82)
    colorbar.set_label("Share of deals (%) · log scale")
    save(fig, output, "joint-payoffs")


def distribution(payoffs, scenario):
    antes = scenario["antes"]
    joint = np.array(scenario["joint"], dtype=np.int64)
    totals = (payoffs[:, None] * antes[0] + payoffs[None, :] * antes[1]).ravel()
    net, inverse = np.unique(totals, return_inverse=True)
    counts = np.zeros(net.size, dtype=np.int64)
    np.add.at(counts, inverse, joint.ravel())
    if int(net @ counts) != scenario["net_sum"]:
        raise ValueError("joint histogram does not reconcile to reported net")
    use = counts > 0
    return net[use], counts[use]


def probability_percent(value, _position):
    return f"{100 * value:g}%"


def payoff_chart(distributions, output):
    fig, axes = plt.subplots(2, 1, figsize=(9.2, 6.4), sharex=True, sharey=True)
    fig.subplots_adjust(left=0.12, right=0.94, top=0.8, bottom=0.12, hspace=0.25)
    heading(fig, "Same initial stake, different payoffs",
            "Single-hand strategy applied to each hand · same 2-unit total Ante")
    keys = sorted(set().union(*(set(d[0]) for d in distributions)))
    x = {value: i for i, value in enumerate(keys)}
    for ax, (nets, counts), name, color in zip(axes, distributions, SCENARIOS, (BLUE, TEAL)):
        rates = counts / counts.sum()
        ax.scatter([x[net] for net in nets], rates, color=color, s=22, zorder=3)
        ax.set_yscale("log")
        ax.yaxis.set_major_formatter(FuncFormatter(probability_percent))
        ax.grid(axis="y")
        ax.set_ylabel("Chance")
        ax.text(0.98, 0.88, name, transform=ax.transAxes, ha="right", color=INK)
    axes[-1].set_xticks(range(len(keys)), [signed(k) for k in keys], rotation=65, fontsize=7)
    axes[-1].set_xlabel("Net units per round (log-scaled probabilities)")
    save(fig, output, "round-payoffs")


def sessions(net, counts, rng):
    balance = np.full(SESSIONS, START, dtype=np.int64)
    cumulative = counts.cumsum()
    snapshots = np.zeros((ROUNDS // 50 + 1, 4))
    snapshots[0] = [START, START, START, 0]
    for step in range(1, ROUNDS + 1):
        active = np.flatnonzero(balance >= MINIMUM)
        draws = rng.integers(int(cumulative[-1]), size=active.size, dtype=np.int64)
        balance[active] += net[np.searchsorted(cumulative, draws, side="right")]
        if step % 50 == 0:
            row = snapshots[step // 50]
            row[:3] = np.quantile(balance, [0.1, 0.5, 0.9], method="inverted_cdf")
            row[3] = np.mean(balance < MINIMUM)
    if np.any(balance < 0) or np.any(np.diff(snapshots[:, 3]) < 0):
        raise AssertionError("invalid bankroll path")
    return snapshots


def bankroll(distributions, output):
    fig, (upper, lower) = plt.subplots(2, 1, figsize=(9.2, 6.4), sharex=True,
                                       gridspec_kw={"height_ratios": [2.4, 1]})
    fig.subplots_adjust(left=0.115, right=0.94, top=0.8, bottom=0.12, hspace=0.24)
    heading(fig, "Equal-stake bankroll paths",
            "10,000 sessions per scenario · 100 starting units · stop below 6")
    checkpoints = np.arange(0, ROUNDS + 1, 50)
    for (net, counts), name, color, seed in zip(distributions, SCENARIOS, (BLUE, TEAL),
                                                np.random.SeedSequence(42).spawn(2)):
        result = sessions(net, counts, np.random.default_rng(seed))
        upper.fill_between(checkpoints, result[:, 0], result[:, 2], color=color, alpha=0.16)
        upper.plot(checkpoints, result[:, 1], label=name, color=color, lw=2.3)
        lower.plot(checkpoints, result[:, 3], color=color, lw=2.3)
        for step in (1_000, 5_000, 10_000):
            p10, median, p90, stopped = result[step // 50]
            print(f"{name} | {step} | {p10:.0f} {median:.0f} {p90:.0f} | {stopped:.2%}")
    upper.set_ylabel("Bankroll (units)")
    upper.set_ylim(bottom=0)
    upper.legend(loc="upper right", frameon=False, labelcolor=INK, fontsize=10)
    lower.set_xlim(0, ROUNDS)
    lower.set_ylim(0, 1.04)
    lower.yaxis.set_major_formatter(PercentFormatter(1))
    lower.xaxis.set_major_formatter(StrMethodFormatter("{x:,.0f}"))
    lower.set_ylabel("Sessions\nstopped")
    lower.set_xlabel("Rounds elapsed")
    for axis in (upper, lower):
        axis.grid(axis="y")
    save(fig, output, "bankroll-sessions")


def frequency(counts, output):
    counts = np.array(counts, dtype=np.int64)
    rates = counts / counts.sum(axis=1, keepdims=True)
    fig, ax = plt.subplots(figsize=(9.2, 5.9))
    fig.subplots_adjust(left=0.23, right=0.9, top=0.78, bottom=0.14)
    heading(fig, "Final hand frequencies",
            "Best five of seven · all deals, including folds")
    ys = np.arange(len(CATEGORIES))
    ax.scatter(rates[0], ys - 0.15, color=BLUE, label="Hand A", s=38)
    ax.scatter(rates[1], ys + 0.15, color=TEAL, label="Hand B", s=38)
    ax.set_yticks(ys, CATEGORIES)
    ax.invert_yaxis()
    ax.set_xscale("log")
    ax.xaxis.set_major_formatter(FuncFormatter(probability_percent))
    ax.set_xlabel("Chance per deal (log scale)")
    ax.legend(loc="lower right", frameon=False)
    ax.grid(axis="x")
    save(fig, output, "hand-frequencies")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("simulation_json", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).parent / "images")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    run = json.loads(args.simulation_json.read_text(encoding="utf-8-sig"))
    if run["schema"] != 1 or run["rounds"] != 10_000_000 or run["seed"] != 42:
        raise ValueError("expected the 10M seed-42 results")
    if run["ruleset"] != "evolution-two-hand-casino-holdem-v2.7.4-main":
        raise ValueError("unexpected ruleset")
    plt.rcParams.update({
        "font.family": "DejaVu Sans", "font.size": 11, "text.color": INK,
        "axes.facecolor": PAPER, "figure.facecolor": PAPER, "axes.labelcolor": INK,
        "xtick.color": MUTED, "ytick.color": INK, "axes.spines.top": False,
        "axes.spines.right": False, "axes.edgecolor": "#c5d0dc", "grid.color": "#d9e2ec",
        "axes.axisbelow": True,
    })
    payoffs = np.array(run["payoffs_in_ante_units"])
    if run["scenarios"][0]["antes"] != [2, 0] or run["scenarios"][1]["antes"] != [1, 1]:
        raise ValueError("unexpected stake comparison")
    distributions = [distribution(payoffs, sc) for sc in run["scenarios"][:2]]
    grid(payoffs, np.array(run["scenarios"][1]["joint"]), args.output)
    payoff_chart(distributions, args.output)
    frequency(run["final_hand_counts"], args.output)
    bankroll(distributions, args.output)


if __name__ == "__main__":
    main()
