# 2 Hand Casino Hold’em research report

Ruleset `evolution-two-hand-casino-holdem-v2.7.4-main` · Visibility `both-active-visible/one-active-hidden-control` · Build `be2ccaa`

## Conditional exact benchmark

The known single-hand EV is **-0.021576458** per Ante. It also applies per Ante to two hands played with the single-hand policy, by linearity of expectation. The sampled benchmark uses 8192 uniformly drawn visible states, seed 2027, with 893970 exact completions per state. The global dual-visible edge is a sampled estimate.

| Quantity | Per Ante | 95% CI |
| --- | ---: | ---: |
| Value of exact second-pair information | 0.000991591 | [0.000853579, 0.001129603] |
| Estimated optimal dual-visible EV | -0.020584867 | [-0.020722879, -0.020446855] |
| Sampled blocker-policy regret | 0.000186027 | [0.000148007, 0.000224048] |

The exact conditional policy changed 355 of 16384 decisions. The sampled blocker policy changed 401. The exact conditional benchmark counted 0 equal-EV decisions.

## Seeded simulation

The first four scenarios initially stake two units in total. EV and Ante edge use the sum of original Antes. Total-stake edge includes Play. Variance and paired net use full-round units. Paired differences are relative to two hands ignoring other cards.

| Rounds | Scenario | EV / Ante | Edge / Ante | Edge / total stake | EV 95% CI | Variance | Correlation |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10000 | One hand, two-unit Ante | -0.000900000 | 0.090000000% | 0.034018748% | [-0.054992382, 0.053192382] | 30.467443504 | — |
| 10000 | Two hands, ignore other cards | -0.024200000 | 2.420000000% | 0.917361638% | [-0.065495554, 0.017095554] | 17.757033143 | 0.251075321 |
| 10000 | Two hands, sampled blocker policy | -0.019450000 | 1.945000000% | 0.737860395% | [-0.060686587, 0.021786587] | 17.706357426 | 0.249004588 |
| 10000 | One hand, modeled visible other pair | 0.007100000 | -0.710000000% | -0.268634128% | [-0.046946020, 0.061146020] | 30.415239884 | — |
| 10000 | One hand, one-unit Ante | -0.000900000 | 0.090000000% | 0.034018748% | [-0.054992382, 0.053192382] | 7.616860876 | — |
| 1000000 | One hand, two-unit Ante | -0.020216000 | 2.021600000% | 0.765686228% | [-0.025364956, -0.015067044] | 27.605912859 | — |
| 1000000 | Two hands, ignore other cards | -0.023635000 | 2.363500000% | 0.895101728% | [-0.027710153, -0.019559847] | 17.292254839 | 0.260444835 |
| 1000000 | Two hands, sampled blocker policy | -0.023195500 | 2.319550000% | 0.879473578% | [-0.027264189, -0.019126811] | 17.237440113 | 0.258224918 |
| 1000000 | One hand, modeled visible other pair | -0.019417000 | 1.941700000% | 0.736287838% | [-0.024562538, -0.014271462] | 27.569275490 | — |
| 1000000 | One hand, one-unit Ante | -0.020216000 | 2.021600000% | 0.765686228% | [-0.025364956, -0.015067044] | 6.901478215 | — |
| 10000000 | One hand, two-unit Ante | -0.019637200 | 1.963720000% | 0.743827924% | [-0.021255684, -0.018018716] | 27.275995449 | — |
| 10000000 | Two hands, ignore other cards | -0.020470000 | 2.047000000% | 0.775391887% | [-0.021754533, -0.019185467] | 17.181230435 | 0.262183575 |
| 10000000 | Two hands, sampled blocker policy | -0.019779350 | 1.977935000% | 0.750004114% | [-0.021061894, -0.018496806] | 17.128071922 | 0.260040828 |
| 10000000 | One hand, modeled visible other pair | -0.018947200 | 1.894720000% | 0.718434780% | [-0.020564615, -0.017329785] | 27.239993138 | — |
| 10000000 | One hand, one-unit Ante | -0.019637200 | 1.963720000% | 0.743827924% | [-0.021255684, -0.018018716] | 6.818998862 | — |

## Joint round outcomes at 10000000 rounds

Win means positive net. Inactive hands contribute zero.

| Scenario | Both positive | Both negative | At least one positive | Net round positive |
| --- | ---: | ---: | ---: | ---: |
| One hand, two-unit Ante | 0.000000000% | 0.000000000% | 47.810200000% | 47.810200000% |
| Two hands, ignore other cards | 31.308010000% | 32.899730000% | 64.295630000% | 46.456660000% |
| Two hands, sampled blocker policy | 31.569160000% | 33.276720000% | 63.958480000% | 46.129920000% |
| One hand, modeled visible other pair | 0.000000000% | 0.000000000% | 47.771090000% | 47.771090000% |
| One hand, one-unit Ante | 0.000000000% | 0.000000000% | 47.810200000% | 47.810200000% |

## Per-hand settlements

| Scenario | Hand | Inactive | Fold | Dealer unqualified | Qualifying win | Qualifying loss | Qualifying tie |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| One hand, two-unit Ante | A | 0 | 1799904 | 2057925 | 2723095 | 3174920 | 244156 |
| One hand, two-unit Ante | B | 10000000 | 0 | 0 | 0 | 0 | 0 |
| Two hands, ignore other cards | A | 0 | 1799904 | 2057925 | 2723095 | 3174920 | 244156 |
| Two hands, ignore other cards | B | 0 | 1800542 | 2057769 | 2721575 | 3176771 | 243343 |
| Two hands, sampled blocker policy | A | 0 | 1813556 | 2056231 | 2720878 | 3165365 | 243970 |
| Two hands, sampled blocker policy | B | 0 | 1814122 | 2056486 | 2719169 | 3167034 | 243189 |
| One hand, modeled visible other pair | A | 0 | 1813556 | 2056231 | 2720878 | 3165365 | 243970 |
| One hand, modeled visible other pair | B | 10000000 | 0 | 0 | 0 | 0 | 0 |
| One hand, one-unit Ante | A | 0 | 1799904 | 2057925 | 2723095 | 3174920 | 244156 |
| One hand, one-unit Ante | B | 10000000 | 0 | 0 | 0 | 0 | 0 |

## Final hand frequencies

| Best five of seven | Hand A | Hand B |
| --- | ---: | ---: |
| High card | 17.405590000% | 17.409650000% |
| Pair | 43.814180000% | 43.830580000% |
| Two pair | 23.502660000% | 23.501060000% |
| Three of a kind | 4.831400000% | 4.828720000% |
| Straight | 4.618900000% | 4.619500000% |
| Flush | 3.021390000% | 3.019430000% |
| Full house | 2.604970000% | 2.592680000% |
| Four of a kind | 0.170000000% | 0.167390000% |
| Straight flush | 0.027770000% | 0.028070000% |
| Royal flush | 0.003140000% | 0.002920000% |

Each JSON and CSV contains integer event totals and joint payoff cells. Per-hand settlement outcomes and final category counts include folded rounds.
