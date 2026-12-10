# Ultimate Texas Hold’em exact results

[Research report](report.md) · [Rules and payout tables](rules.md) · [Seeded simulation](simulation-results.md) · [Performance benchmarks](performance-benchmarks.md) · [Implementation plan](implementation-plan.md)

Optimal play under Evolution’s main-game paytable loses **0.021849714 Ante units per round** on average. The house edge is **2.184971% per Ante**, **1.092486% per opening stake** (Ante and Blind), or **0.526219% per total stake** (including Play). The exact result agrees with the published **2.185% per Ante** reference to its reported precision. Trips is outside this comparison. [Published exact benchmark](https://wizardofodds.com/games/ultimate-texas-hold-em/)

| Available strategy | EV per Ante | Edge per Ante | Edge per opening stake | Edge per total stake |
| --- | ---: | ---: | ---: | ---: |
| Optimal at every street | −0.021849714 | 2.184971% | 1.092486% | 0.526219% |
| Forced Check preflop, then optimal | −0.154968425 | 15.496843% | 7.748421% | 4.781750% |
| Forced Check preflop and flop, then optimal | −0.320333846 | 32.033385% | 16.016692% | 11.493779% |

Delaying the first chance to raise until the flop gives up **0.133118712 Ante units per deal** compared with optimal play. Delaying it until the river gives up **0.298484132**. The later decision sees more cards and caps the Play wager at a lower amount. The optimal policy can already choose to wait with hands that benefit from doing so.

| Policy | Fold | Win | Loss | Tie |
| --- | ---: | ---: | ---: | ---: |
| Optimal | 19.1858% | 46.5689% | 31.0271% | 3.2181% |
| Wait until flop | 20.8162% | 46.3145% | 29.6769% | 3.1924% |
| Wait until river | 21.2981% | 46.2431% | 29.2798% | 3.1790% |

These rates use all deal histories, with folds counted separately from showdown losses. The optimal win rate is about 0.33 percentage points higher than forced-river waiting. The much larger EV difference reflects the amount at stake and the payouts on the hands each strategy takes to showdown.

## Counts and method

All policies cover the same **27,813,810,024,000** equally weighted deal histories, including the identity of the flop. The solver computed **1,755 flop suit orbits** and weighted them back to all **22,100 concrete flops**. The starting-hand totals reconcile across all 169 classes and all 1,326 concrete hole pairs.

| Policy | Net sum in half-Ante units | Stake sum in half-Ante units |
| --- | ---: | ---: |
| Optimal | −1,215,447,575,352 | 230,977,534,970,160 |
| Wait until flop | −8,620,524,690,736 | 180,279,699,240,960 |
| Wait until river | −17,819,409,457,120 | 155,035,259,755,200 |

- **River.** Enumerate 990 disjoint dealer pairs for each known player hand and final board. Compare the sum for Play 1× to the same number of Fold losses.
- **Flop.** Enumerate 1,081 runouts for a fixed player hand and flop. Check uses the average of the best river action for each runout. Compare that with committing Play 2× across those same runouts.
- **Preflop.** Average each fixed 3× or 4× commitment and the optimized flop continuation across all 19,600 flops. Choose once per starting-hand class. Each maximum uses precisely the information visible on that street.

Exact EV ties prefer Check or Fold, then the smaller immediate Play wager. The 3× preflop bet cannot be uniquely best. If the expected signed showdown result is positive, 4× beats 3×. If it is negative, Check followed by always taking 2× has higher EV and the real Check policy can improve on that continuation. If it is zero, 3× and 4× tie. In the full run, 3× was strictly worse than another legal action in all 169 classes.

## Starting hands and board changes

| Class | Check EV | Play 3× EV | Play 4× EV | Best action |
| --- | ---: | ---: | ---: | --- |
| AKs | +0.986740 | +1.317434 | +1.658326 | Play 4× |
| AKo | +0.568928 | +0.865512 | +1.171914 | Play 4× |
| 22 | −0.179478 | −0.294558 | −0.287878 | Check |
| K2s | −0.079920 | −0.138741 | −0.074507 | Play 4× |
| K2o | −0.311296 | −0.447877 | −0.437702 | Check |

There are **69** Play 4× classes and **100** Check classes. K2s is the closest boundary among the 169 classes. Its 4× raise improves on Check by only **0.005413** Ante units while still having negative overall EV.

With **2♣ 2♦**, the solver checks on **A♥ K♠ Q♣** and plays 2× on **A♥ K♠ 2♥**. Each decision accounts for 1,070,190 dealer/runout completions. With **3♣ 5♠** and **2♦ 2♥ 4♦ 4♥**, it Folds when the last board card is **7♦** (Play EV −2.909091) and plays 1× when it is **5♦** (Play EV +0.149495).

## Reproduce

Run from the repository root in PowerShell.

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure

$uth = './out/release/ultimate-texas-holdem/Release/ultimate_texas_holdem.exe'
$policy = "out/uth-policy-$(git rev-parse --short HEAD)"
& $uth exact --output-dir $policy --workers 16 --max-new-partitions 16
& $uth exact --output-dir $policy --workers 16
& $uth solve --street preflop --hole As Ks --exact-dir $policy
& $uth solve --street flop --hole 2c 2d --board Ah Ks 2h
& $uth solve --street flop --hole 2c 2d --board Ah Ks 2h --exact-dir $policy
```

The first exact command bounds new work to 16 partitions. The second resumes the remaining work. Each checkpoint stores an exact partial aggregate and a flop-policy row, with its partition ID, ruleset, solver fingerprint and checksum. Both artifact-backed queries require full coverage. The complete run writes `exact-summary.csv`, `preflop.csv`, `exact-payoffs.csv`, `exact-outcomes.csv` and `exact-metadata.txt`. The CSV files report exact integer counts and half-Ante sums alongside derived EV and edge.

On Windows with MSVC Release and an AMD Ryzen 9 9950X3D, the 16-worker run took 0.39 seconds for the first 16 partitions and 17.96 seconds to resume and finish. The 8- and 16-worker runs produced identical payoff, outcome, class and summary CSVs, and identical strategy and aggregate payloads in all 1,755 partitions.
