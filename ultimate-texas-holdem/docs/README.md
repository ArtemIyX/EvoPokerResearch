<div align="center">
  <h1>Ultimate Texas Hold’em research</h1>
  <p>
    <img alt="Gambling research" src="https://img.shields.io/badge/GAMBLING-research-B45309">
    <img alt="10 million seeded Monte Carlo rounds" src="https://img.shields.io/badge/Monte%20Carlo-10M-087D70">
    <img alt="Exact optimal main-game house edge: 2.184971% per Ante" src="https://img.shields.io/badge/CASINO%20EDGE-2.184971%25%20per%20Ante-B91C1C">
  </p>
  <p><a href="../README.md">Project</a> · <a href="rules.md">Rules</a> · <a href="report.md">Report</a> · <a href="exact-results.md">Exact results</a> · <a href="simulation-results.md">Simulation</a> · <a href="performance-benchmarks.md">Benchmarks</a> · <a href="implementation-plan.md">Plan</a></p>
</div>

**Research only.** Ultimate Texas Hold’em is a real-money gambling game. These results cover the uncapped main wagers. A session can finish ahead even when its strategy has negative expected value.

## Why the casino has an edge

You post both Ante and Blind before seeing cards. Folding loses both. If the dealer fails to qualify, the Ante pushes and the Blind and Play still settle against the dealer’s hand. On a winning hand, the Blind pushes below a straight and pays for a straight or stronger. In the 10M optimal run, Ante and Blind lost about **0.165630** and **0.315565** units per round, while Play gained **0.458705**. The combined exact EV is **−0.021849714 units per Ante**. [Rules and paytable](rules.md) · [Wager contributions](report.md#wager-contribution-10000000-simulated-deals)

| Strategy | Exact house edge per Ante | Exact house edge per total stake |
| --- | ---: | ---: |
| Optimal at every decision | **2.184971%** | **0.526219%** |
| Wait until flop | 15.496843% | 4.781750% |
| Wait until river | 32.033385% | 11.493779% |

The exact calculation covers **27,813,810,024,000** weighted deal histories. In the 10M run, the optimal edge estimate was **2.248985% per Ante**, with a 95% interval of **1.944922%–2.553048%**. The opening stake is two units, so the exact edge on that denominator is **1.092486%**. [Exact and simulated comparison](report.md#ev-and-house-edge)

## 169-hand strategy

The matrix shows which action has the highest expected net for each class. The number in each cell is its advantage over the next-best action, in Ante units. **K2s** is the closest boundary. Play 4× improves on Check by **0.005413** units, and its own EV is **−0.074507**. This can be the best decision even though the hand is expected to lose money overall.

<div align="center">
  <img src="images/preflop-strategy.png" width="850" alt="13 by 13 matrix of all 169 starting-hand classes with optimal Check or Play 4× and the EV gap to the next-best action.">
</div>

Checking keeps the option to raise after seeing more cards. With **2♣ 2♦**, the solver checks on **A♥ K♠ Q♣** and plays 2× on **A♥ K♠ 2♥**. With **3♣ 5♠** and **2♦ 2♥ 4♦ 4♥**, it Folds if the last board card is **7♦** (Play EV **−2.909091**) and plays 1× if it is **5♦** (Play EV **+0.149495**). Folding costs two units in both cases. [Exact decision examples](exact-results.md#starting-hands-and-board-changes)

The preflop 69 classes cover **37.707391% of deals** because pairs, suited hands, and offsuit hands have different numbers of concrete combinations. Later-street percentages use the rounds that reach that decision. [Action denominators](report.md#actions-by-street)

<div align="center">
  <img src="images/street-actions.png" width="850" alt="Exact percentages that place Play at each street, conditional on reaching that street, for all three policies.">
</div>

## 100-unit bankroll

Each policy starts **10,000 sessions** with **100 units** and runs up to **10,000 rounds**. Every round has a one-unit Ante, a one-unit Blind and capacity for a four-unit Play. A session stops before opening another round with fewer than **six units**. Its stopped balance remains in the percentile calculations. The lines show medians and the bands show the 10th–90th percentiles across all starting sessions.

| Rounds elapsed | Optimal stopped | Wait until flop stopped | Wait until river stopped |
| ---: | ---: | ---: | ---: |
| 1,000 | 5,481 (54.81%) | 8,660 (86.60%) | 9,915 (99.15%) |
| 5,000 | 8,449 (84.49%) | 9,968 (99.68%) | 10,000 (100.00%) |
| 10,000 | 9,083 (90.83%) | 9,999 (99.99%) | 10,000 (100.00%) |

The median optimal balance was **5.5 units** at 1,000 rounds. Its 90th percentile was **238 units** at the same checkpoint. The chart samples each policy’s exact main-game net payoff histogram from `exact-payoffs.csv`. It uses NumPy PCG64 with seed **42** and three child streams for the policy cohorts. The stop percentages are estimates from those finite sessions.

<div align="center">
  <img src="images/bankroll-sessions.png" width="900" alt="Median and 10th to 90th percentile balances plus cumulative stop rates, from 100 units over up to 10,000 rounds.">
</div>

## Final hand frequencies

Each point represents the player’s best five of seven cards over all scheduled deals, including completed boards for folded hands. The exact census contains **133,784,560** seven-card hands. It finds **4,324** royal flushes (**0.003232%**). The 10M simulation contained **309** (**0.003090%**). [Counts and showdown frequencies](report.md#final-player-hand-frequencies)

<div align="center">
  <img src="images/hand-frequencies.png" width="850" alt="Log-scale exact and simulated player hand probabilities from high card to royal flush.">
</div>

## Net payoff distribution

The distribution counts main-game net after stakes. It shows common outcomes such as **−2** for a Fold and rarer high payouts, including qualifying royal-flush wins. [EV and outcome breakdown](report.md#win-rates-and-outcomes)

<div align="center">
  <img src="images/round-payoffs.png" width="850" alt="Exact log-scale probabilities for common round payoffs and rare wins of more than ten units.">
</div>

## Regenerate the charts

The published figures use the verified exports in `out/uth-phase6/exact` and `out/uth-phase6/runs`. The [project README](../README.md#build-and-reproduce) builds fresh exports. With NumPy and Matplotlib available, run:

```powershell
python -B ultimate-texas-holdem/tools/generate_charts.py --exact-dir out/uth-phase6/exact --simulation-dir out/uth-phase6/runs
```

The script writes five PNGs to `docs/images/` and prints the bankroll checkpoints. The published charts used NumPy 2.5.5 and Matplotlib 3.11.2. Use `--output out/uth-charts` to render a separate copy.
