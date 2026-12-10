"""Plot the verified exact results and simulate finite-bankroll sessions."""
import argparse
import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import ListedColormap
from matplotlib.patches import Patch
from matplotlib.ticker import PercentFormatter, StrMethodFormatter
import numpy as np

from generate_report import CATEGORIES, POLICIES, RANKS, document, validate_exact, write_csv


INK = "#172b40"
MUTED = "#456176"
GRID = "#dce5ed"
TEAL = "#006c63"
LIGHT_TEAL = "#d6f1e9"
RED = "#923b32"
LIGHT_RED = "#ffe4da"
BLUE = "#295888"
SEED = 42
SESSIONS = 10_000
ROUNDS = 10_000
START = 100
RESERVE = 5


plt.rcParams.update({
    "font.family": "DejaVu Sans",
    "font.size": 11,
    "text.color": INK,
    "axes.labelcolor": INK,
    "axes.titlecolor": INK,
    "axes.spines.top": False,
    "axes.spines.right": False,
    "axes.edgecolor": GRID,
    "xtick.color": MUTED,
    "ytick.color": MUTED,
    "grid.color": GRID,
})


def heading(figure, title, caption):
    figure.text(0.06, 0.963, title, fontsize=22, weight="bold", va="top")
    caption_y = 0.963 - 0.39 / figure.get_figheight()
    figure.text(0.06, caption_y, caption, fontsize=11, color=MUTED, va="top")


def export(figure, path):
    figure.savefig(path, dpi=160, facecolor="white", metadata={"Software": "Texas Hold'em Bonus Poker"})
    plt.close(figure)


def chart_strategy(hands, path):
    rows = {row["hand"]: row for row in hands if row["policy"] == POLICIES[0]}
    ranks = RANKS[::-1]
    actions = np.zeros((13, 13))
    figure, axis = plt.subplots(figsize=(9.4, 9.4))
    figure.subplots_adjust(left=0.075, right=0.97, top=0.855, bottom=0.10)
    heading(figure, "Starting-hand strategy", "Exact continuation EV relative to folding, in Ante units")
    for x, col in enumerate(ranks):
        for y, row in enumerate(ranks):
            hand = (row + col + "s" if y < x else col + row + "o" if y > x else row + col)
            source = rows[hand]
            value = (int(source["continue_net"]) - int(source["fold_net"])) / int(source["rounds"])
            play = source["action"] == "continue"
            actions[y, x] = play
            color = TEAL if play else RED
            axis.text(x, y - 0.15, hand, ha="center", va="center", weight="bold", color=color, fontsize=9)
            axis.text(x, y + 0.21, f"{value:+.3f}", ha="center", va="center", color=INK, fontsize=7)
    axis.imshow(actions, cmap=ListedColormap([LIGHT_RED, LIGHT_TEAL]), vmin=0, vmax=1)
    axis.set_xticks(np.arange(13), ranks)
    axis.set_yticks(np.arange(13), ranks)
    axis.tick_params(top=True, labeltop=True, bottom=False, labelbottom=False, length=0)
    axis.set_xticks(np.arange(14) - 0.5, minor=True)
    axis.set_yticks(np.arange(14) - 0.5, minor=True)
    axis.tick_params(which="minor", length=0)
    axis.grid(which="minor", color="white", linewidth=1.2)
    figure.legend(handles=[Patch(color=LIGHT_TEAL, label="Continue for 2×"),
                           Patch(color=LIGHT_RED, label="Fold and lose Ante")],
                  loc="lower center", ncols=2, frameon=False, bbox_to_anchor=(0.5, 0.045))
    export(figure, path)


def chart_frequencies(exact, path):
    figure, axis = plt.subplots(figsize=(8.8, 5.7))
    figure.subplots_adjust(left=0.25, right=0.925, top=0.84, bottom=0.14)
    heading(figure, "How often each hand occurs",
            "Exact best five of seven across all deals, including completed folds")
    rates = np.asarray(exact["all_ranks"]) / exact["rounds"]
    baseline = 0.00001
    axis.barh(CATEGORIES, rates - baseline, left=baseline, color=TEAL, height=0.54)
    axis.invert_yaxis()
    axis.set_xscale("log")
    axis.set_xlim(baseline, 1)
    axis.set_xlabel("Chance per deal (log scale)")
    axis.set_xticks([0.00001, 0.0001, 0.001, 0.01, 0.1, 1],
                    ["0.001%", "0.01%", "0.1%", "1%", "10%", "100%"])
    axis.grid(axis="x")
    axis.set_axisbelow(True)
    for position, rate in enumerate(rates):
        axis.text(rate * 1.07, position, f"{rate:.4%}", va="center", fontsize=9, weight="bold")
    export(figure, path)


def chart_forced_checks(exact, path):
    figure, axis = plt.subplots(figsize=(8.8, 4.1))
    figure.subplots_adjust(left=0.28, right=0.96, top=0.79, bottom=0.19)
    heading(figure, "The cost of forced checks",
            "Exact Ante house edge with preflop reoptimized for each policy")
    labels = ["Optimal", "Force flop check", "Force turn check", "Force both checks"]
    edges = [-exact["policies"][policy]["reoptimized"]["net"] / exact["rounds"] for policy in POLICIES]
    axis.barh(labels, edges, color=[TEAL, BLUE, BLUE, BLUE], height=0.58)
    axis.invert_yaxis()
    axis.set_xlim(0, 0.45)
    axis.xaxis.set_major_formatter(PercentFormatter(1))
    axis.grid(axis="x")
    axis.set_axisbelow(True)
    for position, edge in enumerate(edges):
        axis.text(edge + 0.009, position, f"{edge:.2%}", va="center", weight="bold")
    export(figure, path)


def bankroll(payoffs):
    rng = np.random.Generator(np.random.PCG64(SEED))
    cumulative = np.cumsum(payoffs, dtype=np.int64)
    balance = np.full(SESSIONS, START, dtype=np.int64)
    checkpoints, traces = [], []
    for round_number in range(ROUNDS + 1):
        active = balance >= RESERVE
        if round_number % 25 == 0:
            p10, median, p90 = np.quantile(balance, [0.1, 0.5, 0.9], method="inverted_cdf")
            checkpoints.append({"seed": SEED, "starting_balance": START, "reserve": RESERVE,
                                "sessions": SESSIONS, "round": round_number,
                                "p10": int(p10), "median": int(median), "p90": int(p90),
                                "stopped": int(np.count_nonzero(~active)),
                                "ahead": int(np.count_nonzero(balance > START))})
            traces.append(balance[:8].copy())
        if round_number < ROUNDS:
            draws = rng.integers(cumulative[-1], size=int(np.count_nonzero(active)))
            balance[active] += np.searchsorted(cumulative, draws, side="right") - 5
    assert min(balance) >= 0
    assert all(a["stopped"] <= b["stopped"] for a, b in zip(checkpoints, checkpoints[1:]))
    return checkpoints, np.asarray(traces)


def chart_bankroll(checkpoints, traces, path):
    figure, (axis, stopped) = plt.subplots(2, 1, figsize=(9.5, 7.1), sharex=True,
                                           gridspec_kw={"height_ratios": [2.4, 1]})
    figure.subplots_adjust(left=0.12, right=0.965, top=0.85, bottom=0.091, hspace=0.17)
    heading(figure, "What happens to 100 units?",
            "10,000 optimal-play sessions with a five-unit reserve · PCG64 seed 42")
    x = [row["round"] for row in checkpoints]
    p10, median, p90 = ([row[key] for row in checkpoints] for key in ("p10", "median", "p90"))
    axis.fill_between(x, p10, p90, color=LIGHT_TEAL, label="10th–90th percentile", zorder=1)
    axis.plot(x, traces, color=BLUE, alpha=0.24, linewidth=0.8, zorder=2)
    axis.plot(x, median, color=TEAL, linewidth=2.2, label="Median", zorder=3)
    axis.axhline(START, linewidth=0.9, color=MUTED, linestyle="--")
    axis.set_ylabel("Balance (Ante units)")
    axis.set_ylim(bottom=0)
    axis.legend(handles=[*axis.get_legend_handles_labels()[0], Patch(color="#bacddd", label="8 sample paths")],
                loc="upper right", frameon=False, fontsize=9)
    rates = [row["stopped"] / row["sessions"] for row in checkpoints]
    stopped.fill_between(x, 0, rates, color=LIGHT_RED)
    stopped.plot(x, rates, color=RED, linewidth=2)
    stopped.text(x[-1] - 140, rates[-1] - 0.19, f"{rates[-1]:.2%}", color=RED,
                 ha="right", fontsize=12, weight="bold")
    stopped.set_ylabel("Sessions stopped")
    stopped.set_xlabel("Round cap")
    stopped.set_ylim(0, 1)
    stopped.yaxis.set_major_formatter(PercentFormatter(1))
    stopped.xaxis.set_major_formatter(StrMethodFormatter("{x:,.0f}"))
    stopped.set_xlim(0, ROUNDS)
    for subplot in (axis, stopped):
        subplot.grid(axis="y")
        subplot.set_axisbelow(True)
    export(figure, path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exact", type=Path, required=True)
    parser.add_argument("--hands", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    options = parser.parse_args()
    exact = document(options.exact)
    with options.hands.open(newline="", encoding="utf-8") as file:
        hands = list(csv.DictReader(file))
    validate_exact(exact, hands)

    images = options.output / "images"
    images.mkdir(parents=True, exist_ok=True)
    data = options.output / "data"
    data.mkdir(parents=True, exist_ok=True)
    optimal = exact["policies"][POLICIES[0]]["reoptimized"]
    checkpoints, traces = bankroll(optimal["payoffs"])
    write_csv(data / "bankroll.csv", checkpoints)
    chart_strategy(hands, images / "preflop-strategy.png")
    chart_frequencies(exact, images / "hand-frequencies.png")
    chart_forced_checks(exact, images / "forced-checks.png")
    chart_bankroll(checkpoints, traces, images / "bankroll-sessions.png")
    for checkpoint in checkpoints:
        if checkpoint["round"] in (0, 100, 1000, 5000, 10000):
            print(checkpoint)
    played = sum(row["policy"] == POLICIES[0] and row["action"] == "continue" for row in hands)
    print(f"optimal preflop classes: {played} continue, {169 - played} fold")
    print(f"exact Ante edge: {-optimal['net'] / optimal['rounds']:.9%}")


if __name__ == "__main__":
    main()
