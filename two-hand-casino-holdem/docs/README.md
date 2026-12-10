<div align="center">
  <h1>2 Hand Casino Hold’em research</h1>
  <p>
    <img alt="Gambling research" src="https://img.shields.io/badge/GAMBLING-research-B45309">
    <img alt="10 million seeded Monte Carlo rounds" src="https://img.shields.io/badge/Monte%20Carlo-10M-087D70">
    <img alt="Exact casino edge when ignoring the other hand: 2.157646% of Ante" src="https://img.shields.io/badge/CASINO%20EDGE%20%28ignore%20other%20pair%29-2.157646%25%20of%20Ante-B91C1C">
  </p>
  <p><a href="../README.md">Project</a> · <a href="rules.md">Rules</a> · <a href="report.md">Report</a> · <a href="exact-results.md">Exact results</a> · <a href="simulation-results.md">Simulation</a> · <a href="performance-benchmarks.md">Benchmarks</a> · <a href="implementation-plan.md">Plan</a></p>
</div>

**Research only.** This is a real-money gambling game. The study measures long-run risk and return under a published paytable. A winning session is possible even with negative expected value.

## Why the casino has an edge

You commit the Ante before seeing cards. Folding costs one unit per Ante. Playing against a qualifying dealer can lose three units, while a nonqualifying dealer returns the Play wager and pays only the Ante. The exact calculation weights these outcomes alongside qualifying wins, ties and high-hand Ante bonuses. Even the best flop strategy that ignores the other pair averages **−0.021576458 units per Ante**.

## What seeing the second pair changes

Use the visible cards to calculate the net value of Play, counting each legal dealer and runout completion. Play if the average exceeds the guaranteed Fold loss of one unit. With enough funds and separate settlement, maximizing each position's EV also maximizes total EV. The same dealer can correlate the results without changing this additive calculation.

Hold 8♣ 7♦ on 2♣ 2♥ Q♥. If the other pair is 9♣ 6♠, Play returns **−1.036008** units on average, so Fold. If it is 9♥ 6♥, Play returns **−0.985184**, so Play. Both calculations enumerate all **893,970** completions for that visible state.

The 8,192-state held-out benchmark estimates an **optimal dual-visible house edge of 2.05849% per Ante** (95% CI **2.04469% to 2.07229%**), about **0.09916 percentage points** below the exact edge when ignoring the other pair. Each sampled state is solved exactly. The global dual-visible edge is a statistical estimate. The one-active-position case with an unbet but visible pair is a labeled model assumption.

## One winning hand and the combined round

On 10 million common deals, splitting two Ante units across two positions and ignoring the other pair produced a profit on at least one hand in **64.30%** of rounds. The combined round profited in **46.46%**. In **600,317** rounds, Hand A returned +3 and Hand B returned −3, leaving zero net. The split hands' net correlation was **+0.262**. Round variance was **17.18** units² with split stakes and **27.28** units² with one double-sized Ante.

<div align="center">
  <img src="images/joint-payoffs.png" width="760" alt="Joint payoff heatmap for two one-unit Antes sharing a board and dealer">
  <img src="images/round-payoffs.png" width="760" alt="Round payoff probabilities for one two-unit Ante versus two one-unit Antes">
</div>

## 100-unit bankroll over 10,000 rounds

Each curve uses 10,000 sessions. A session stakes two Ante units per round and stops before the next deal when its balance is below six units, the maximum needed to cover both Ante and Play. Stopped balances carry forward. The shaded region is the 10th to 90th percentile across all sessions. Each curve samples its scenario's empirical payoff distribution from the 10M run.

| Rounds elapsed | One two-unit Ante stopped | Two one-unit Antes stopped |
| ---: | ---: | ---: |
| 1,000 | 63.06% | 56.98% |
| 5,000 | 88.65% | 88.86% |
| 10,000 | 94.05% | 95.25% |

<div align="center">
  <img src="images/bankroll-sessions.png" width="760" alt="Bankroll percentiles and cumulative stop rates for 10,000 sessions per scenario">
</div>

## Final hand frequencies

Each point is the frequency of a final best-five-of-seven hand. All scheduled boards contribute, including those for folded positions, so the category frequencies describe the deal rather than the set of hands shown down.

<div align="center">
  <img src="images/hand-frequencies.png" width="760" alt="Log-scale final hand frequencies by hand, from high card to royal flush">
</div>
