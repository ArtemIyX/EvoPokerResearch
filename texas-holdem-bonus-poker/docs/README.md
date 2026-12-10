<div align="center">
  <h1>Texas Hold’em Bonus Poker research</h1>
  <p>
    <img alt="Gambling research" src="https://img.shields.io/badge/GAMBLING-research-B45309">
    <img alt="10 million seeded Monte Carlo rounds" src="https://img.shields.io/badge/Monte%20Carlo-10M-087D70">
    <img alt="Exact optimal main-game house edge, 2.036922% per Ante" src="https://img.shields.io/badge/CASINO%20EDGE-2.036922%25%20per%20Ante-B91C1C">
  </p>
  <p><a href="../README.md">Project and reproduction</a> · <a href="rules.md">Rules</a> · <a href="report.md">Results and data</a> · <a href="performance.md">Benchmarks</a> · <a href="implementation-plan.md">Implementation plan</a></p>
</div>

**Research only.** This is a gambling game. The study covers the main wagers under Evolution’s paytable. The best strategy still loses money on average, and individual sessions can finish above or below their starting balance.

## Why the casino has an edge

The Ante is mandatory and costs one unit on a fold or a dealer win. When the player wins, only a straight or stronger earns Ante profit. Over all deals the Ante averages **−0.411959** units. The preflop, flop, and turn wagers together gain about **+0.391590** units per deal under optimal play. The resulting exact EV is **−0.020369219 units per deal**, a **2.036922% house edge per Ante**. The player wagers about **3.8181 units per deal** on average, giving a **0.533491% house edge per total wagered**. The 10M simulation estimated **2.0581% per Ante**, with a 95% interval of **1.8407%–2.2755%**. [Exact and simulated results](report.md#expected-value-and-house-edge) · [Wager contributions](report.md#wager-contributions)

## Optimal decisions

Preflop, compare the EV of posting two more units and following the best later decisions with the **−1 unit** fold. On the flop and turn, a one-unit wager wins one unit on a showdown win, loses one unit on a loss, and pushes on a tie. Its marginal EV is the difference between the conditional win and loss probabilities. Bet when that difference is positive. Checking on the flop still leaves the turn bet available, so the two later decisions can be optimized independently. The solver checks on a zero marginal EV and folds on a tied preflop comparison. Maximizing at each visible state and carrying those choices back to preflop maximizes EV across all legal main-game strategies under these assumptions. [Implementation plan and solver equations](implementation-plan.md#phase-3--turn-flop-and-preflop-exact-solvers)

<div align="center">
  <img src="images/preflop-strategy.png" width="780" alt="Starting-hand matrix. Green cells continue and red cells fold. Each cell shows continuation EV minus fold EV.">
</div>

Continue with **164** of the 169 classes and fold **32o, 42o, 52o, 62o, and 72o**. These classes account for **4.5249%** of starting deals. For example, continuing **72o** is worth **−1.031301** units, so folding loses less. Continuing **72s** is worth **−0.768076** units, so it improves on folding. With **A♠ A♦** on **2♣ 3♣ 4♣**, a **5♣** turn makes checking best (one-unit bet EV **−0.08243**), while a **9♦** gives the bet EV **+0.49712**. [Starting-hand CSV](data/hands.csv) · [Exact decision examples](report.md#preflop-decision-examples)

<div align="center">
  <img src="images/forced-checks.png" width="780" alt="Exact Ante edge rises from 2.04% under optimal play to 18.41% with a forced flop check, 21.80% with a forced turn check, and 37.81% with both checks forced.">
</div>

The chart lets preflop adapt to each restriction. On the original optimal preflop range, giving up the flop bet costs **0.163924** Ante units per deal and giving up the turn bet costs **0.198144**. The report includes both comparisons and paired Monte Carlo intervals. [Forced-check comparisons](report.md#how-much-the-optional-bets-are-worth)

## Hand frequencies

<div align="center">
  <img src="images/hand-frequencies.png" width="780" alt="Exact best-five-of-seven hand frequencies on a log scale. Ordinary pairs are most frequent and royal flushes are rarest.">
</div>

The chart uses all dealt player hands, completing the board hypothetically for folds. The full report also gives frequencies at actual showdowns, where the preflop decision changes the mix of starting hands. [Frequency table](report.md#best-five-hand-frequencies) · [Frequency CSV](data/hand-frequencies.csv)

## 100-unit bankroll

<div align="center">
  <img src="images/bankroll-sessions.png" width="820" alt="Eight trajectory examples, cohort median, 10th to 90th percentile band, and the cumulative stop rate across 10,000 rounds.">
</div>

Each of **10,000 sessions** starts with **100 Ante units**. Before each round it must have at least **five units** to cover the Ante and all legal bets. Once below five, it stops and its final balance stays in the cohort percentiles. The simulation samples independent round payoffs from the exact optimal-play histogram using NumPy PCG64 seed **42**.

| Round cap | Median balance | 10th–90th percentile | Sessions stopped | Sessions above 100 |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 98 | 52–143 | 62 (0.62%) | 4,756 |
| 1,000 | 55 | 2–219 | 4,461 (44.61%) | 3,877 |
| 5,000 | 3 | 1–266 | 7,985 (79.85%) | 1,816 |
| 10,000 | 3 | 1–124 | 8,901 (89.01%) | 1,033 |

The median fell to three units by round 5,000 because most sessions had stopped. At round 10,000, 1,033 balances still exceeded the starting 100 units. [Bankroll checkpoints](data/bankroll.csv) · [Exact payoff histogram](data/exact.json)
