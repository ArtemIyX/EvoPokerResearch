# Three Card Poker report

Ruleset `evolution-three-card-poker-v1`, paytable `evolution-2024-12-30`, code revision `f1edf3859e5d`. Both modes use Q-6-4 with a one-unit Ante, one-unit Play when placed, and one unit on each side wager. The model uses a fair 52-card deck and a hidden dealer hand. See the [rules and paytables](rules.md).

Simulation used 10000000 rounds, seed `42` and 4 requested worker(s). Deals use `mt19937_64` and partial Fisher-Yates with rejection before modulo. Deltas are simulated minus exact. Confidence intervals describe sampling uncertainty in the simulated results.

## Main outcomes

Showdown rates use played rounds with a qualifying dealer. Positive net on all rounds uses Ante, Play, and Ante Bonus together.

| Event | Eligible population | Exact count | Exact rate | Simulated count | Simulated rate | Simulated 95% Wilson CI | Delta (pp) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Player chose Play | All deals | 274517600/407170400 | 67.420814% | 6743210/10000000 | 67.432100% | [67.403048, 67.461139]% | +0.011286 |
| Player folded | All deals | 132652800/407170400 | 32.579186% | 3256790/10000000 | 32.567900% | [32.538861, 32.596952]% | -0.011286 |
| Dealer qualifies | All deals | 283361120/407170400 | 69.592760% | 6957242/10000000 | 69.572420% | [69.543896, 69.600929]% | -0.020340 |
| Played against a nonqualifying dealer | All deals | 85493652/407170400 | 20.997020% | 2100265/10000000 | 21.002650% | [20.977415, 21.027907]% | +0.005630 |
| Player showdown wins | Qualifying showdowns | 97354684/189023948 | 51.503889% | 2392407/4642945 | 51.527791% | [51.482331, 51.573249]% | +0.023902 |
| Player showdown losses | Qualifying showdowns | 91401616/189023948 | 48.354516% | 2244042/4642945 | 48.332298% | [48.286844, 48.377754]% | -0.022219 |
| Showdown ties | Qualifying showdowns | 267648/189023948 | 0.141595% | 6496/4642945 | 0.139911% | [0.136552, 0.143353]% | -0.001684 |
| Profitable main-game rounds | All deals | 182871048/407170400 | 44.912658% | 4493209/10000000 | 44.932090% | [44.901262, 44.962922]% | +0.019432 |
| Flat main-game rounds | All deals | 249216/407170400 | 0.061207% | 6057/10000000 | 0.060570% | [0.059064, 0.062114]% | -0.000637 |
| Losing main-game rounds | All deals | 224050136/407170400 | 55.026135% | 5500734/10000000 | 55.007340% | [54.976504, 55.038172]% | -0.018795 |
| 6 Card Bonus royal flush (best five of six) | Six-card bonus hands | 188/20358520 | 0.000923% | 90/10000000 | 0.000900% | [0.000732, 0.001106]% | -0.000023 |

## Player hand frequencies

Straight flush includes Mini Royal. Exact counts use distinct player hands.

| Event | Eligible population | Exact count | Exact rate | Simulated count | Simulated rate | Simulated 95% Wilson CI | Delta (pp) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| High card | Player hands | 16440/22100 | 74.389140% | 7436613/10000000 | 74.366130% | [74.339060, 74.393182]% | -0.023010 |
| Pair | Player hands | 3744/22100 | 16.941176% | 1695816/10000000 | 16.958160% | [16.934914, 16.981431]% | +0.016984 |
| Flush | Player hands | 1096/22100 | 4.959276% | 495948/10000000 | 4.959480% | [4.946041, 4.972953]% | +0.000204 |
| Straight | Player hands | 720/22100 | 3.257919% | 326237/10000000 | 3.262370% | [3.251377, 3.273399]% | +0.004451 |
| Three of a kind | Player hands | 52/22100 | 0.235294% | 23467/10000000 | 0.234670% | [0.231690, 0.237688]% | -0.000624 |
| Straight flush (including Mini Royal) | Player hands | 48/22100 | 0.217195% | 21919/10000000 | 0.219190% | [0.216311, 0.222108]% | +0.001995 |

## Wager economics

EV is signed net in units per round. Hit rate is the fraction of rounds with positive net. The exact combined hit rate is unavailable because the exact analysis enumerates the wager marginals. The combined EV sums those marginal means. Initial stake excludes Play, while total stake includes Play where placed. RTP is 100% minus house edge on the same basis. EV and edge intervals are approximate 95% intervals. The 6 Card Bonus royal-flush count above helps assess sampling uncertainty for its rare top payout.

| Wager | Initial stake (units) | Exact hit rate | Simulated hit rate (95% Wilson CI) | Exact EV | Simulated EV (95% CI) | EV delta |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Main (Ante, Play and Ante Bonus) | 1 | 44.912658% | 44.932090% [44.901262, 44.962922]% | -0.033730 | -0.033009 [-0.034026, -0.031993] | +0.000720 |
| Pair Plus | 1 | 25.610860% | 25.633870% [25.606818, 25.660940]% | -0.044887 | -0.043483 [-0.045412, -0.041554] | +0.001404 |
| 6 Card Bonus | 1 | 7.279822% | 7.285390% [7.269298, 7.301515]% | -0.085614 | -0.085082 [-0.088449, -0.081715] | +0.000532 |
| Combined | 3 | n/a | 26.751720% [26.724293, 26.779165]% | -0.164231 | -0.161575 [-0.166014, -0.157135] | +0.002656 |

| Wager | Stake basis | Exact edge | Simulated edge (95% CI) | Edge delta (pp) | Exact RTP | Simulated RTP |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Main (Ante, Play and Ante Bonus) | Initial stake | 3.372981% | 3.300950% [3.199328, 3.402572]% | -0.072031 | 96.627019% | 96.699050% |
| Main (Ante, Play and Ante Bonus) | Total stake | 2.014672% | 1.971516% [1.910680, 2.032351]% | -0.043157 | 97.985328% | 98.028484% |
| Pair Plus | Initial stake | 4.488688% | 4.348300% [4.155439, 4.541161]% | -0.140388 | 95.511312% | 95.651700% |
| Pair Plus | Total stake | 4.488688% | 4.348300% [4.155439, 4.541161]% | -0.140388 | 95.511312% | 95.651700% |
| 6 Card Bonus | Initial stake | 8.561408% | 8.508210% [8.171536, 8.844884]% | -0.053198 | 91.438592% | 91.491790% |
| 6 Card Bonus | Total stake | 8.561408% | 8.508210% [8.171536, 8.844884]% | -0.053198 | 91.438592% | 91.491790% |
| Combined | Initial stake | 5.474359% | 5.385820% [5.237849, 5.533791]% | -0.088539 | 94.525641% | 94.614180% |
| Combined | Total stake | 4.469828% | 4.397400% [4.276510, 4.518291]% | -0.072427 | 95.530172% | 95.602600% |

## Exact strategy comparison

The solver compared Q-6-4 with the per-hand EV optimum across 22100 concrete player hands. The action differed on 0 hands, and 0 hands had equal Play and Fold EV.

| Policy | Play rate | EV per Ante (units) | Edge per Ante | Edge per total main stake | EV delta from optimal |
| --- | ---: | ---: | ---: | ---: | ---: |
| Q-6-4 | 67.420814% | -0.033730 | 3.372981% | 2.014672% | +0.000000 |
| Exact-optimal Play/Fold | 67.420814% | -0.033730 | 3.372981% | 2.014672% | +0.000000 |
