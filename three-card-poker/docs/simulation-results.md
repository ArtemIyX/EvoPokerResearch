# Three Card Poker seeded simulation results

Single-threaded MSVC Release runs used Q–6–4, seed `42`, and a one-unit Ante. The 10K smoke used the main game. The larger runs added one unit each of Pair Plus and 6 Card Bonus. Each larger run repeats the same opening deals because the seed and deal algorithm are fixed. The intervals below describe sampling uncertainty within a run and the runs are correlated.

## Main game

EV includes Ante, Play, and Ante Bonus. The exact net is −13,733,780 units across 407,170,400 player–dealer assignments. Edge per Ante uses one Ante unit per round. Edge per total stake also counts each additional Play unit.

| Rounds | Player EV per round | Edge per Ante | Difference from exact (pp) | Approx. 95% edge interval | Edge per total stake |
| --- | ---: | ---: | ---: | ---: | ---: |
| 10,000 | −0.039600000 | 3.960000% | +0.587019 | 0.758413–7.161587% | 2.354900% |
| 1,000,000 | −0.032305000 | 3.230500% | −0.142481 | 2.908934–3.552066% | 1.929949% |
| 10,000,000 | −0.033009500 | 3.300950% | −0.072031 | 3.199328–3.402572% | 1.971516% |
| 12,000,000 | −0.032992250 | 3.299225% | −0.073756 | 3.206454–3.391996% | 1.970410% |
| Exact | −0.033729809 | 3.372981% | 0 | Exact enumeration | 2.014672% |

The 10K smoke played 6,816 hands and folded 3,184, for 16,816 units staked and −396 units net. The exact edge falls within each approximate 95% interval. The 10M interval's half-width was 0.101622 percentage points. The 12M follow-up reduced it to 0.092771 points, meeting the 0.10-point target.

## Side bets and combined EV

Each side-bet edge uses its one-unit stake. The combined edge uses three initial units per round. The combined estimate uses the actual round payoff, so its interval includes covariance between wagers.

| Rounds | Wager | Player EV per round | Edge | Difference from exact (pp) | Approx. 95% edge interval |
| --- | --- | ---: | ---: | ---: | ---: |
| 1M | Pair Plus | −0.040004000 | 4.000400% | −0.488288 | 3.388247–4.612553% |
| 1M | 6 Card Bonus | −0.089340000 | 8.934000% | +0.372592 | 7.926975–9.941025% |
| 1M | Combined | −0.161649000 | 5.388300% | −0.086059 | 4.934629–5.841971% |
| 10M | Pair Plus | −0.043483000 | 4.348300% | −0.140388 | 4.155439–4.541161% |
| 10M | 6 Card Bonus | −0.085082100 | 8.508210% | −0.053198 | 8.171536–8.844884% |
| 10M | Combined | −0.161574600 | 5.385820% | −0.088539 | 5.237849–5.533791% |
| 12M | Pair Plus | −0.043340083 | 4.334008% | −0.154679 | 4.157901–4.510116% |
| 12M | 6 Card Bonus | −0.083973667 | 8.397367% | −0.164042 | 8.087277–8.707456% |
| 12M | Combined | −0.160306000 | 5.343533% | −0.130826 | 5.207811–5.479255% |
| Exact | Pair Plus | −0.044886878 | 4.488688% | 0 | Exact enumeration |
| Exact | 6 Card Bonus | −0.085614082 | 8.561408% | 0 | Exact enumeration |
| Exact | Combined | −0.164230769 | 5.474359% | 0 | Exact enumeration |

The 1M, 10M, and 12M runs observed 6, 90, and 114 six-card royal flushes. Their exact probability is 188 / 20,358,520 per round. With only six hits, the 1M 6 Card Bonus interval is especially sensitive to the normal approximation. The CLI reports a Wilson interval for the hit rate and a separate approximate interval for EV or edge.

A separate 10K same-deal comparison of Q–6–4 with dealer mimic estimated a Q–6–4 advantage of +0.001700 units per round, with approximate 95% interval [−0.002136, +0.005536].

| Rounds | Wagers | Simulation time | Observed throughput |
| --- | --- | ---: | ---: |
| 10K | Main | 0.0011 s | 9.13M rounds/s |
| 1M | All | 0.574 s | 1.74M rounds/s |
| 10M | All | 5.914 s | 1.69M rounds/s |
| 12M | All | 7.138 s | 1.68M rounds/s |

Time covers dealing, settlement, and statistics. It excludes exact enumeration and terminal output. Use the commands and exact baseline in the [Three Card Poker README](../README.md) to reproduce the runs. Change `--rounds` to `12000000` for the precision follow-up or add `--compare dealer-mimic` to the 10K command for the paired comparison.
