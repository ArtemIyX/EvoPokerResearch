# Texas Hold’em Bonus Poker research report

Ruleset `evolution-texas-holdem-bonus-poker-v2.7.4-main`. Exact coverage includes all **55,627,620,048,000** weighted deals. The simulations use one worker and seed **42** with a common deal stream per run. The runs restart from that seed and share their initial deals.

## Expected value and house edge

EV is net profit per round in units of one Ante. Ante edge is minus that EV as a percentage. Total-wager edge divides the loss by all units posted, including refunded wagers. The published benchmarks implied by Evolution's rounded RTP values are 2.04% and 0.53%. [Evolution published RTP](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=118)

| Source | Rounds | EV | Ante edge | Total-wager edge | EV 95% CI | Ante edge 95% CI | Total-wager edge 95% CI |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Exact | 55,627,620,048,000 | -0.020369 | 2.0369% | 0.5335% | — | — | — |
| Seeded simulation | 10,000 | +0.001900 | -0.1900% | -0.0499% | [-0.066590, +0.070390] | [-7.0390%, 6.6590%] | [-1.8500%, 1.7501%] |
| Seeded simulation | 1,000,000 | -0.021935 | 2.1935% | 0.5749% | [-0.028804, -0.015066] | [1.5066%, 2.8804%] | [0.3947%, 0.7550%] |
| Seeded simulation | 10,000,000 | -0.020581 | 2.0581% | 0.5390% | [-0.022755, -0.018407] | [1.8407%, 2.2755%] | [0.4820%, 0.5960%] |

## How much the optional bets are worth

Reoptimized policies recompute the preflop choice for each restriction. Frozen policies keep the optimal policy's preflop choice. The last column estimates the EV difference on matched deals from the 10,000,000-round run.

| Policy | Preflop | Exact EV | Ante edge | Total-wager edge | EV lost | Preflop classes changed | Paired 95% CI |
| --- | --- | --- | --- | --- | --- | --- | --- |
| optimal | reoptimized | -0.020369 | 2.0369% | 0.5335% | +0.000000 | 0 | [+0.000000, +0.000000] |
| force-flop-check | reoptimized | -0.184099 | 18.4099% | 5.4940% | +0.163730 | 1 | [+0.163355, +0.164234] |
| force-flop-check | frozen | -0.184294 | 18.4294% | 5.4651% | +0.163924 | 0 | [+0.163424, +0.164215] |
| force-turn-check | reoptimized | -0.218009 | 21.8009% | 6.5796% | +0.197640 | 2 | [+0.197244, +0.198206] |
| force-turn-check | frozen | -0.218513 | 21.8513% | 6.5123% | +0.198144 | 0 | [+0.197617, +0.198411] |
| force-both-check | reoptimized | -0.378070 | 37.8070% | 13.5565% | +0.357701 | 8 | [+0.356502, +0.358290] |
| force-both-check | frozen | -0.382437 | 38.2437% | 13.1444% | +0.362068 | 0 | [+0.361075, +0.362592] |

| Policy | Preflop | Simulated rounds | Simulated EV | EV minus exact | Ante edge | Total-wager edge |
| --- | --- | --- | --- | --- | --- | --- |
| optimal | reoptimized | 10,000 | +0.001900 | +0.022269 | -0.1900% | -0.0499% |
| optimal | reoptimized | 1,000,000 | -0.021935 | -0.001566 | 2.1935% | 0.5749% |
| optimal | reoptimized | 10,000,000 | -0.020581 | -0.000212 | 2.0581% | 0.5390% |
| force-flop-check | reoptimized | 10,000 | -0.164600 | +0.019499 | 16.4600% | 4.9289% |
| force-flop-check | reoptimized | 1,000,000 | -0.185478 | -0.001379 | 18.5478% | 5.5379% |
| force-flop-check | reoptimized | 10,000,000 | -0.184375 | -0.000276 | 18.4375% | 5.5024% |
| force-flop-check | frozen | 10,000 | -0.161200 | +0.023094 | 16.1200% | 4.7921% |
| force-flop-check | frozen | 1,000,000 | -0.185606 | -0.001312 | 18.5606% | 5.5064% |
| force-flop-check | frozen | 10,000,000 | -0.184400 | -0.000107 | 18.4400% | 5.4683% |
| force-turn-check | reoptimized | 10,000 | -0.199500 | +0.018509 | 19.9500% | 6.0409% |
| force-turn-check | reoptimized | 1,000,000 | -0.219511 | -0.001502 | 21.9511% | 6.6287% |
| force-turn-check | reoptimized | 10,000,000 | -0.218306 | -0.000297 | 21.8306% | 6.5885% |
| force-turn-check | frozen | 10,000 | -0.193500 | +0.025013 | 19.3500% | 5.7835% |
| force-turn-check | frozen | 1,000,000 | -0.219923 | -0.001410 | 21.9923% | 6.5571% |
| force-turn-check | frozen | 10,000,000 | -0.218595 | -0.000082 | 21.8595% | 6.5145% |
| force-both-check | reoptimized | 10,000 | -0.363100 | +0.014970 | 36.3100% | 13.0424% |
| force-both-check | reoptimized | 1,000,000 | -0.378447 | -0.000377 | 37.8447% | 13.5746% |
| force-both-check | reoptimized | 10,000,000 | -0.377977 | +0.000093 | 37.7977% | 13.5540% |
| force-both-check | frozen | 10,000 | -0.356600 | +0.025837 | 35.6600% | 12.2754% |
| force-both-check | frozen | 1,000,000 | -0.383594 | -0.001157 | 38.3594% | 13.1863% |
| force-both-check | frozen | 10,000,000 | -0.382415 | +0.000023 | 38.2415% | 13.1437% |

### Interval checks

Pointwise normal intervals use per-round profits, ratio residuals for the total-wager edge, and per-deal differences for paired contrasts. A single nominal 95% interval can miss by sampling variation. The intervals across sample sizes and policies are correlated.

All checked intervals included their exact reference.

## Outcome and action rates

Fold and profit-sign rates use all deals. Showdown rates and optional bet rates use only hands that continued preflop. Both optional decisions are reached on every continued hand.

| Metric | Exact | 10,000,000 rounds |
| --- | --- | --- |
| Fold rate | 4.5249% | 4.5254% |
| Net positive rate | 46.5786% | 46.5835% |
| Net zero rate | 3.7940% | 3.7874% |
| Net negative rate | 49.6274% | 49.6291% |
| Showdown win rate | 48.7861% | 48.7915% |
| Showdown tie rate | 3.9738% | 3.9669% |
| Showdown loss rate | 47.2401% | 47.2416% |
| Flop bet rate | 46.7044% | 46.7175% |
| Turn bet rate | 48.4619% | 48.4607% |
| Mean amount wagered | 3.818103 | 3.818201 |

## Best-five hand frequencies

All-dealt frequencies complete folded hands hypothetically. Showdown frequencies describe only the player hands that actually continued under the optimal policy.

| Player rank | Exact all-dealt | Simulated all-dealt | Exact showdown | Simulated showdown |
| --- | --- | --- | --- | --- |
| High card | 17.411920% | 17.396360% | 17.332737% | 17.322204% |
| Pair | 43.822546% | 43.851990% | 43.766532% | 43.790100% |
| Two pair | 23.495536% | 23.497270% | 23.537629% | 23.538352% |
| Three of a kind | 4.829870% | 4.825740% | 4.849451% | 4.845929% |
| Straight | 4.619382% | 4.618110% | 4.621867% | 4.622016% |
| Flush | 3.025494% | 3.018690% | 3.076150% | 3.068105% |
| Full house | 2.596102% | 2.593810% | 2.613731% | 2.612654% |
| Four of a kind | 0.168067% | 0.167180% | 0.170065% | 0.169050% |
| Straight flush | 0.027851% | 0.027760% | 0.028461% | 0.028364% |
| Royal flush | 0.003232% | 0.003090% | 0.003376% | 0.003226% |

## Wager contributions

Each entry divides the wager's total net result by all rounds, including rounds without that wager.

| Wager | Exact EV | Simulated EV |
| --- | --- | --- |
| Ante | -0.411959 | -0.412011 |
| Preflop 2× | +0.029522 | +0.029596 |
| Flop 1× | +0.163924 | +0.163820 |
| Turn 1× | +0.198144 | +0.198014 |

## Preflop decision examples

Folding yields −1 Ante unit. The margin is continuation EV minus fold EV. The 169-class export gives the exact comparison for each policy.

| Hand | Continue EV | Margin over fold | Optimal action |
| --- | --- | --- | --- |
| 32o | -1.155927 | -0.155927 | fold |
| 72o | -1.031301 | -0.031301 | fold |
| K2o | -0.102668 | +0.897332 | continue |
| A2o | +0.184373 | +1.184373 | continue |
| AKo | +0.999317 | +1.999317 | continue |
| AKs | +1.194024 | +2.194024 | continue |
| AA | +2.788899 | +3.788899 | continue |

## Data

- [Exact counts and payoff histograms](data/exact.json)
- [Seeded 10,000-round run](data/simulation-10000.json)
- [Seeded 1,000,000-round run](data/simulation-1000000.json)
- [Seeded 10,000,000-round run](data/simulation-10000000.json)
- [Policy comparisons CSV](data/policies.csv)
- [Hand-frequency CSV](data/hand-frequencies.csv)
- [169 starting-hand classes CSV](data/hands.csv)
