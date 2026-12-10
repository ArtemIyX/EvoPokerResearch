"""Render research charts from the verified exact and 10M simulation exports."""
import argparse
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import ListedColormap
from matplotlib.patches import Patch
from matplotlib.ticker import FuncFormatter, PercentFormatter, StrMethodFormatter
import numpy as np

from generate_report import POLICY_NAMES, RANK_NAMES, STREETS, exact_actions
from report_inputs import POLICIES, RANKS, load_report_inputs


PAPER = "#f4f7fb"
INK = "#18273b"
MUTED = "#496078"
GRID = "#d1dae6"
COLORS = ("#24578c", "#08796d", "#a54827")
STARTING_RANKS = "AKQJT98765432"
SESSIONS = ROUNDS = 10_000
START_HALF = 200
RESERVE_HALF = 12
BANKROLL_SEED = 42
CHECKPOINTS = (1_000, 5_000, 10_000)


def caption(fig, title, detail):
    fig.text(0.08, 0.94, title, size=22, weight="bold", color=INK)
    fig.text(0.08, 0.892, detail, size=11, color=MUTED)


def save(fig, output, stem):
    fig.savefig(output / f"{stem}.png", dpi=160)
    plt.close(fig)


def preflop_chart(exact, output):
    codes = np.zeros((13, 13), dtype=int)
    names = {}
    actions = ("Check", "Play 4x", "Play 3x")
    colors = ("#dbe6f3", COLORS[0], COLORS[2])
    for row, first in enumerate(STARTING_RANKS):
        for col, second in enumerate(STARTING_RANKS):
            if row == col:
                hand = first + second
            elif row < col:
                hand = first + second + "s"
            else:
                hand = second + first + "o"
            result = exact.preflop[hand]
            codes[row, col] = actions.index(result["action"])
            # Calculate from the original integer numerators so rounding the
            # displayed gap never affects the selected action.
            nets = sorted(result[key] for key in ("check_net", "play_3x_net", "play_4x_net"))
            gap = (nets[-1] - nets[-2]) / (2 * result["deals"])
            names[row, col] = (hand, gap)

    fig, axis = plt.subplots(figsize=(10.2, 10.4))
    fig.subplots_adjust(left=0.1, right=0.95, bottom=0.10, top=0.84)
    caption(fig, "169 starting hands, solved exactly",
            "Pairs on the diagonal · suited above · offsuit below · EV gap to next-best action in Ante units")
    axis.imshow(codes, cmap=ListedColormap(colors), vmin=0, vmax=len(actions) - 1)
    axis.set_xticks(range(13), STARTING_RANKS)
    axis.set_yticks(range(13), STARTING_RANKS)
    axis.tick_params(top=True, labeltop=True, bottom=False, labelbottom=False, length=0, pad=5)
    axis.set_xticks(np.arange(-0.5, 13, 1), minor=True)
    axis.set_yticks(np.arange(-0.5, 13, 1), minor=True)
    axis.tick_params(which="minor", length=0)
    axis.grid(which="minor", color=PAPER, linewidth=1.2)
    for (row, col), (hand, gap) in names.items():
        color = "white" if codes[row, col] else INK
        axis.text(col, row - 0.14, hand, ha="center", va="center", size=11,
                  weight="bold", color=color)
        axis.text(col, row + 0.22, f"+{gap:.3f}", ha="center", va="center", size=8, color=color)
    for spine in axis.spines.values():
        spine.set_visible(False)
    handles = [
        Patch(color=color, label=f"{action.replace('x', '×')} · {np.count_nonzero(codes == i)} classes")
        for i, (action, color) in enumerate(zip(actions, colors)) if np.any(codes == i)
    ]
    fig.legend(handles=handles, loc="lower center", ncol=len(handles), frameon=False,
               bbox_to_anchor=(0.52, 0.035))
    save(fig, output, "preflop-strategy")


def percent_tick(value, _position):
    return f"{100 * value:g}%"


def hand_chart(exact, sample, output):
    fig, axis = plt.subplots(figsize=(10.0, 6.4))
    fig.subplots_adjust(left=0.27, right=0.93, bottom=0.13, top=0.80)
    caption(fig, "Final player hand frequencies",
            "Best five of seven · scheduled boards include folded deals · log scale")
    ranks = np.arange(len(RANKS))
    census = [exact.hand_frequencies[rank] / exact.hand_frequency_total for rank in RANKS]
    estimates = [sample.metrics["all_deals"][f"final_rank_{rank}_count"] / sample.rounds for rank in RANKS]
    axis.scatter(census, ranks - 0.15, color=COLORS[0], s=44, label="Exact seven-card census")
    axis.scatter(estimates, ranks + 0.15, color=COLORS[1], s=38, marker="D", label="10M seeded deals")
    axis.set_yticks(ranks, [RANK_NAMES[rank] for rank in RANKS])
    axis.invert_yaxis()
    axis.set_xscale("log")
    axis.xaxis.set_major_formatter(FuncFormatter(percent_tick))
    axis.grid(axis="x")
    axis.set_xlabel("Chance per scheduled player hand")
    axis.legend(loc="lower right", frameon=False)
    save(fig, output, "hand-frequencies")


def street_chart(exact, output):
    fig, axes = plt.subplots(3, 1, figsize=(10, 7.7), sharex=True)
    fig.subplots_adjust(left=0.245, right=0.94, bottom=0.11, top=0.82, hspace=0.66)
    caption(fig, "Where each policy commits the Play wager",
            "Exact rates among rounds that reach each decision · earlier raises end betting")
    for axis, (street, label, _) in zip(axes, STREETS):
        play = {"preflop": ("play_3x", "play_4x"), "flop": ("play_2x",), "river": ("play_1x",)}[street]
        for i, (policy, color) in enumerate(zip(POLICIES, COLORS)):
            counts = exact_actions(exact, policy)
            rate = sum(counts[f"{street}_{key}_count"] for key in play) / counts[f"{street}_decision_count"]
            axis.barh(i, rate, height=0.45, color=color)
            axis.text(rate + 0.015, i, f"{rate:.1%}", va="center", color=INK, size=10)
        axis.set_yticks(range(len(POLICIES)), [POLICY_NAMES[policy] for policy in POLICIES])
        axis.invert_yaxis()
        axis.set_title(label, loc="left", weight="bold", color=INK)
        axis.set_xlim(0, 1.07)
        axis.grid(axis="x")
    axes[-1].xaxis.set_major_formatter(PercentFormatter(1))
    axes[-1].set_xlabel("Placed a Play wager")
    save(fig, output, "street-actions")


def payoff_chart(exact, output):
    fig, axes = plt.subplots(2, 1, figsize=(10.5, 8.0))
    fig.subplots_adjust(left=0.13, right=0.95, bottom=0.13, top=0.76, hspace=0.45)
    caption(fig, "Exact net payoff by policy",
            "Main-game net includes Ante, Blind and Play · log-scaled probabilities")
    payoff_keys = sorted(set().union(*(exact.payoffs[policy] for policy in POLICIES)))
    for axis, keys, label in zip(axes, ([x for x in payoff_keys if x <= 20],
                                       [x for x in payoff_keys if x > 20]),
                                ("Up to +10 units", "More than +10 units")):
        positions = {payoff: i for i, payoff in enumerate(keys)}
        for i, (policy, color) in enumerate(zip(POLICIES, COLORS)):
            rows = {payoff: count for payoff, count in exact.payoffs[policy].items()
                    if payoff in positions}
            axis.scatter([positions[payoff] + 0.15 * (i - 1) for payoff in rows],
                         [count / exact.deals for count in rows.values()], color=color,
                         label=POLICY_NAMES[policy], s=25)
        axis.set_title(label, loc="left", weight="bold", color=INK)
        axis.set_xticks(range(len(keys)), [f"{payoff / 2:+g}" if payoff else "0" for payoff in keys],
                        size=8, rotation=55)
        axis.set_yscale("log")
        axis.yaxis.set_major_formatter(FuncFormatter(percent_tick))
        axis.set_ylabel("Chance")
        axis.grid(axis="y")
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper center", frameon=False, ncol=3,
               bbox_to_anchor=(0.54, 0.855))
    axes[-1].set_xlabel("Net units per round")
    save(fig, output, "round-payoffs")


def simulate_bankroll(bins, rng):
    """Sample exact weighted net payoffs and keep every stopped balance in the cohort."""
    payouts = np.array(sorted(bins), dtype=np.int64)
    cumulative = np.cumsum([bins[value] for value in payouts], dtype=np.int64)
    balances = np.full(SESSIONS, START_HALF, dtype=np.int64)
    rounds = np.arange(0, ROUNDS + 1, 50)
    values = np.empty((len(rounds), 3))
    stopped = np.zeros(len(rounds), dtype=np.int64)
    values[0] = START_HALF / 2
    for step in range(1, ROUNDS + 1):
        active = np.flatnonzero(balances >= RESERVE_HALF)
        picks = rng.integers(int(cumulative[-1]), size=active.size, dtype=np.int64)
        balances[active] += payouts[np.searchsorted(cumulative, picks, side="right")]
        if step % 50 == 0:
            row = step // 50
            values[row] = np.quantile(balances, (0.10, 0.50, 0.90), method="inverted_cdf") / 2
            stopped[row] = np.count_nonzero(balances < RESERVE_HALF)
    if np.any(balances < 0) or np.any(np.diff(stopped) < 0):
        raise AssertionError("Invalid bankroll path or stop count")
    return rounds, values, stopped


def bankroll_chart(exact, output):
    fig = plt.figure(figsize=(11.1, 7.0))
    grid = fig.add_gridspec(2, 3, height_ratios=(1.75, 1))
    fig.subplots_adjust(left=0.095, right=0.95, bottom=0.12, top=0.80, wspace=0.18, hspace=0.54)
    caption(fig, "Bankroll survival from 100 units",
            "10,000 sessions per policy · reserve six units · median and 10th–90th percentiles")
    lower = fig.add_subplot(grid[1, :])
    axes = []
    end = []
    for i, (policy, color, seed) in enumerate(zip(POLICIES, COLORS, np.random.SeedSequence(BANKROLL_SEED).spawn(3))):
        shared = axes[0] if axes else None
        axis = fig.add_subplot(grid[0, i], sharey=shared)
        axes.append(axis)
        rounds, values, stopped = simulate_bankroll(exact.payoffs[policy], np.random.default_rng(seed))
        p10, median, p90 = values.T
        axis.fill_between(rounds, p10, p90, color=color, alpha=0.17)
        axis.plot(rounds, median, color=color, lw=2.2)
        axis.set_title(POLICY_NAMES[policy], loc="left", weight="bold", color=color)
        if i:
            axis.tick_params(labelleft=False)
        lower.plot(rounds, stopped / SESSIONS, color=color, lw=2.2, label=POLICY_NAMES[policy])
        for step in CHECKPOINTS:
            row = step // 50
            print(f"{POLICY_NAMES[policy]} | {step:,} | {p10[row]:g} / {median[row]:g} / {p90[row]:g}"
                  f" | {stopped[row]:,} ({stopped[row] / SESSIONS:.2%})")
        end.append(f"{stopped[-1] / SESSIONS:.2%}")
    for axis in (*axes, lower):
        axis.set_xlim(0, ROUNDS)
        axis.grid(axis="y")
        axis.xaxis.set_major_formatter(StrMethodFormatter("{x:,.0f}"))
    for axis, label in zip(axes, end):
        axis.set_xticks((0, 5_000, 10_000))
        axis.set_ylim(bottom=0)
        axis.text(0.97, 0.93, f"{label} stopped", ha="right", va="top",
                  transform=axis.transAxes, color=MUTED, size=9)
    axes[0].set_ylabel("Balance (units)")
    lower.set_ylim(0, 1.04)
    lower.yaxis.set_major_formatter(PercentFormatter(1))
    lower.legend(loc="lower right", ncol=1, frameon=False)
    lower.set_ylabel("Sessions stopped")
    lower.set_xlabel("Rounds elapsed")
    save(fig, output, "bankroll-sessions")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exact-dir", type=Path, required=True)
    parser.add_argument("--simulation-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "docs" / "images")
    args = parser.parse_args()
    exact, (sample,) = load_report_inputs(args.exact_dir, args.simulation_dir, (10_000_000,))
    args.output.mkdir(parents=True, exist_ok=True)
    plt.rcParams.update({
        "font.family": "DejaVu Sans", "font.size": 11, "text.color": INK,
        "axes.facecolor": PAPER, "figure.facecolor": PAPER, "axes.labelcolor": INK,
        "xtick.color": MUTED, "ytick.color": INK, "axes.spines.top": False,
        "axes.spines.right": False, "axes.edgecolor": GRID, "grid.color": GRID,
        "axes.axisbelow": True,
    })
    preflop_chart(exact, args.output)
    hand_chart(exact, sample, args.output)
    street_chart(exact, args.output)
    payoff_chart(exact, args.output)
    bankroll_chart(exact, args.output)


if __name__ == "__main__":
    main()
