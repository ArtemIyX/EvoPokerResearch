# Casino Hold’em seeded simulations

[Exact results](exact-results.md) · [Full report](report.md) · [Build and reproduce](../README.md#build-and-reproduce)

The serial `std::mt19937_64` stream uses nine partial Fisher–Yates draws, with rejection sampling for unbiased bounds. Seed `42` is reused for every size, so smaller runs are prefixes of larger runs. All policies are evaluated on each deal, using the checked policy artifact for both exact strategies.

| Rounds | Policy | EV per Ante | Edge per Ante | Edge per total stake |
| ---: | --- | ---: | ---: | ---: |
| Exact | With flop | −0.021576458 | 2.157646% | 0.817348% |
| 10,000 | With flop | +0.002900000 | −0.290000% | −0.110132% |
| 1,000,000 | With flop | −0.021637000 | 2.163700% | 0.819885% |
| 10,000,000 | With flop | −0.021910500 | 2.191050% | 0.829927% |
| Exact | Hole only | −0.078813598 | 7.881360% | 2.643066% |
| 10,000 | Hole only | −0.053900000 | 5.390000% | 1.808361% |
| 1,000,000 | Hole only | −0.079427000 | 7.942700% | 2.663782% |
| 10,000,000 | Hole only | −0.078952900 | 7.895290% | 2.647785% |

The positive 10k estimate for the optimal flop policy has a wide 95% EV interval of **[−0.050722, +0.056522]**. Its exact loss falls inside the interval. The 10M estimate is about **0.40 standard errors** below exact EV and has a 95% EV interval of **[−0.023528, −0.020293]**. The corresponding 95% edge per total stake is **[0.768621%, 0.891233%]** using a covariance-aware ratio interval. The hole-only 10M EV interval **[−0.080687, −0.077219]** also contains exact EV.

The 10M paired gain for seeing the flop is **0.057042400** Ante units per round, with 95% interval **[0.056433928, 0.057650872]**. Exact gain is **0.057237139**. Comparing on the same deals reduces variance. The 10M run dealt **309 player royal flushes**, of which **253** earned +102 units and **42** earned +100 units. Rare payouts contribute material noise in shorter runs. [Exact and simulated frequency tables](report.md#final-player-hand-frequency)
