"""Render research charts from the Casino Hold'em exact JSON export."""

import argparse
import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
from matplotlib.ticker import FixedLocator, FuncFormatter, StrMethodFormatter
import numpy as np


SESSIONS = 10_000
ROUNDS = 10_000
START = 100
MINIMUM = 3
SEED = 42
PAPER = "#f8fafd"
INK = "#172b47"
MUTED = "#495e77"
BLUE = "#3973aa"
TEAL = "#087d70"
RED = "#a43545"


def heading(fig, title, subtitle):
    fig.text(0.08, 0.92, title, color=INK, fontsize=22, weight="bold")
    fig.text(0.08, 0.865, subtitle, color=MUTED)


def save(fig, output, name):
    fig.savefig(output / name, dpi=160)
    plt.close(fig)


def hand_chart(exact, output):
    counts = exact["final_hand_counts"]
    total = sum(counts.values())
    if total != 133_784_560:
        raise ValueError("unexpected seven-card count")
    fig, axis = plt.subplots(figsize=(9.2, 6.1))
    fig.subplots_adjust(left=0.235, right=0.89, top=0.79, bottom=0.14)
    heading(fig, "Final player hand chances", f"Exact frequencies across {total:,} seven-card sets.")
    probabilities = np.array(list(counts.values())) * 100 / total
    rows = np.arange(len(counts))
    axis.set_xscale("log")
    axis.set_xlim(0.001, 150)
    axis.xaxis.set_major_locator(FixedLocator([0.001, 0.01, 0.1, 1, 10, 100]))
    axis.xaxis.set_major_formatter(FuncFormatter(lambda value, _: f"{value:g}%"))
    axis.hlines(rows, 0.001, probabilities, color="#a9c7d9", lw=3)
    axis.scatter(probabilities, rows, color=BLUE, s=48, zorder=3)
    for row, chance in zip(rows, probabilities):
        label = f"{chance:.2f}%" if chance >= 1 else f"{chance:.5f}%"
        axis.annotate(label, (chance, row), xytext=(8, 0),
                      textcoords="offset points", va="center", color=INK, fontsize=10)
    axis.set_yticks(rows, list(counts))
    axis.set_ylim(len(rows) - 0.4, -0.6)
    axis.set_xlabel("Chance per deal (log scale)")
    axis.grid(axis="x")
    save(fig, output, "hand-probabilities.png")


def payoff_chart(payoffs, weights, output):
    fig, axis = plt.subplots(figsize=(9.2, 5.3))
    fig.subplots_adjust(left=0.125, right=0.95, top=0.79, bottom=0.17)
    heading(fig, "Net payoffs from one round", "Exact optimal flop policy with a one-unit Ante and no side bets.")
    percentages = weights * 100 / weights.sum()
    locations = np.arange(payoffs.size)
    floor = 0.00005
    colors = [RED if net < 0 else TEAL if net > 0 else MUTED for net in payoffs]
    axis.bar(locations, percentages - floor, bottom=floor, width=0.65, color=colors, zorder=3)
    axis.set_yscale("log")
    axis.set_ylim(floor, 120)
    axis.yaxis.set_major_locator(FixedLocator([0.0001, 0.001, 0.01, 0.1, 1, 10, 100]))
    axis.yaxis.set_major_formatter(FuncFormatter(lambda value, _: f"{value:g}%"))
    axis.set_xticks(locations, [f"{value:+d}".replace("-", "−") if value else "0" for value in payoffs])
    for location, chance in zip(locations, percentages):
        label = f"{chance:.1f}%" if chance >= 1 else f"{chance:.3g}%"
        axis.annotate(label, (location, chance), xytext=(0, 5), textcoords="offset points",
                      ha="center", va="bottom", color=INK, fontsize=8)
    axis.set_xlabel("Net change in Ante units")
    axis.set_ylabel("Chance (log scale)")
    axis.grid(axis="y")
    save(fig, output, "net-payoff-distribution.png")


def bankroll_chart(payoffs, weights, output):
    rng = np.random.Generator(np.random.PCG64(SEED))
    cumulative = weights.cumsum()
    balance = np.full(SESSIONS, START, dtype=np.int64)
    checkpoints = np.arange(0, ROUNDS + 1, 50)
    percentile = np.empty((len(checkpoints), 3))
    examples = np.empty((len(checkpoints), 4))
    stopped = np.empty(len(checkpoints))

    def snapshot(index):
        percentile[index] = np.quantile(balance, [0.1, 0.5, 0.9], method="inverted_cdf")
        examples[index] = balance[:4]
        stopped[index] = 100 * np.mean(balance < MINIMUM)

    snapshot(0)
    for step in range(1, ROUNDS + 1):
        active = np.flatnonzero(balance >= MINIMUM)
        draws = rng.integers(int(cumulative[-1]), size=active.size, dtype=np.int64)
        balance[active] += payoffs[np.searchsorted(cumulative, draws, side="right")]
        if step % 50 == 0:
            snapshot(step // 50)

    if np.any(balance < 0) or np.any(np.diff(stopped) < 0):
        raise AssertionError("invalid bankroll path")
    fig, (upper, lower) = plt.subplots(2, 1, figsize=(9.2, 6.4), sharex=True,
                                       gridspec_kw={"height_ratios": [2.4, 1]})
    fig.subplots_adjust(left=0.115, right=0.94, top=0.79, bottom=0.11, hspace=0.23)
    heading(fig, "A 100-unit bankroll over 10,000 rounds",
            "10,000 sessions · 1-unit Ante · play stops below 3 units")
    upper.fill_between(checkpoints, percentile[:, 0], percentile[:, 2], color="#add8de",
                       alpha=0.7, label="Middle 80% of sessions")
    upper.plot(checkpoints, percentile[:, 1], color=TEAL, lw=2.6, label="Median")
    for index, path in enumerate(examples.T):
        upper.plot(checkpoints, path, color=BLUE, lw=0.9, alpha=0.55,
                   label="First four sessions" if index == 0 else None)
    upper.set_ylabel("Bankroll (units)")
    upper.set_ylim(bottom=0)
    upper.legend(loc="upper left", frameon=False, labelcolor=INK, fontsize=10)
    lower.plot(checkpoints, stopped, color=RED, lw=2)
    lower.fill_between(checkpoints, stopped, color="#e8b6bc", alpha=0.45)
    lower.set_xlim(0, ROUNDS)
    lower.set_ylim(0, 104)
    lower.set_yticks([0, 50, 100], ["0%", "50%", "100%"])
    lower.xaxis.set_major_formatter(StrMethodFormatter("{x:,.0f}"))
    lower.set_xlabel("Rounds elapsed")
    lower.set_ylabel("Sessions\nstopped")
    for axis in (upper, lower):
        axis.grid(axis="y")
    save(fig, output, "bankroll-sessions.png")
    for step in (1_000, 5_000, 10_000):
        p10, median, p90 = (int(value) for value in percentile[step // 50])
        print(f"{step} {p10} {median} {p90} {stopped[step // 50]:.2f}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exact_json", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).parent / "images")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    exact = json.loads(args.exact_json.read_text(encoding="utf-8-sig"))
    if exact["schema"] != 1 or exact["method"] != "exact" or exact["ruleset"] != "evolution-casino-holdem-v2.7.4-main":
        raise ValueError("expected Casino Hold'em exact results")
    row = exact["policies"][0]
    if row["policy"] != "Optimal with flop":
        raise ValueError("expected optimal flop policy")
    payouts = sorted((int(change), count) for change, count in row["payoff_counts"].items())
    payoffs, weights = np.array(payouts, dtype=np.int64).T
    if weights.sum() != exact["rounds"] or payoffs @ weights != row["net"]:
        raise ValueError("invalid payout histogram")

    plt.rcParams.update({
        "font.family": "DejaVu Sans", "font.size": 11,
        "text.color": INK, "axes.facecolor": PAPER, "figure.facecolor": PAPER,
        "axes.labelcolor": INK, "xtick.color": MUTED, "ytick.color": INK,
        "axes.spines.top": False, "axes.spines.right": False,
        "axes.edgecolor": "#c5d0dc", "grid.color": "#d9e2ec",
        "axes.axisbelow": True,
    })
    hand_chart(exact, args.output)
    payoff_chart(payoffs, weights, args.output)
    bankroll_chart(payoffs, weights, args.output)


if __name__ == "__main__":
    main()
