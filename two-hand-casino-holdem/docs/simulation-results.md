# Seeded simulation and bankroll method

[Conclusions](README.md) · [Generated report](report.md) · [Exact results](exact-results.md)

The CLI uses `std::mt19937_64` and unbiased bounded draws for a partial Fisher–Yates shuffle. The 10k, 1M and 10M runs use serial seed 42. The smaller runs share prefixes with the larger run. All scenarios in a run settle the same deals, including a one-unit control and a modeled one-active-position visible-pair case. Outcomes and category counts include precomputed runouts on folded rounds. Profit means positive net payout after stakes.

| 10M scenario | Net units | Main units staked | EV per Ante | Edge per total stake |
| --- | ---: | ---: | ---: | ---: |
| One hand, Ante 2 | −392,744 | 52,800,384 | −0.019637200 | 0.743828% |
| Split, ignore the other pair | −409,400 | 52,799,108 | −0.020470000 | 0.775392% |
| Split, sampled blockers | −395,587 | 52,744,644 | −0.019779350 | 0.750004% |

House edge per Ante uses the initial stake. Edge per total stake also counts Play wagers. The 10M split control's 95% EV interval includes the exact value. The one-hand control's 10M interval narrowly misses it, an observed sampling deviation. The 1M results' 95% intervals include it for both controls.

The blocker policy improved the same-deal split net by **0.0013813** units per round (95% CI **0.0010502 to 0.0017124**), or **0.00069065** per Ante. The blind split's covariance was **1.78446 units²**. The sum of both marginal variances plus twice the covariance equals the combined round variance. Interval formulas use sample standard errors for EV and paired differences, Wilson intervals for event rates, and the ratio delta method for loss per unit of total stake.

## Bankroll chart

The script reconstructs each scenario's net-round distribution from the 10M joint payoff counts, then samples independent rounds within each session. It uses NumPy PCG64 with seed 42 and two child streams from `SeedSequence(42)`. Both conditions use the single-visible strategy. Each scenario starts 10,000 sessions with 100 units and runs up to 10,000 rounds, freezing balances below 6 before the next deal. Percentiles use the inverted empirical CDF over all starting sessions. The input histogram is an estimate from the seed-42 deals, so checkpoint rates also carry that source of uncertainty.

| Round | One Ante, P10 / median / P90 | Split Antes, P10 / median / P90 |
| ---: | ---: | ---: |
| 1,000 | 0 / 4 / 260 | 2 / 5 / 222 |
| 5,000 | 0 / 4 / 138 | 1 / 4 / 105 |
| 10,000 | 0 / 4 / 4 | 1 / 4 / 5 |

See the [project README](../README.md) for reproduction commands.
