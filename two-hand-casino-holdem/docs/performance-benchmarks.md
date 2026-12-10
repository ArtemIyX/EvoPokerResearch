# Performance and exactness

[Conclusions](README.md) · [Exact results](exact-results.md) · [Generated report](report.md)

Measured on Windows with an AMD Ryzen 9 9950X3D (16 cores, 32 logical processors), Visual Studio 18 MSVC and the CMake Release preset. Times are single runs. Monte Carlo uses one worker and seed 42. The conditional benchmark uses 16 workers.

## Exact counting

`profile --hand-a As Ks --hand-b Ad 7c --flop Qs Js 2d` runs direct settlement and the range oracle on the same state and verifies payoff and outcome parity before timing a representative completed board.

| Stage | Wall time | Work |
| --- | ---: | --- |
| Direct conditional oracle | 24.760 ms | 893,970 hidden completions |
| Range conditional oracle | 10.307 ms | Same completions, **2.40×** speedup |
| Completed-board prefix setup | 0.078 ms | Rank and index each eligible pair |
| Completed-board prefix queries | 143.276 ms | 1,070,190 ordered player-pair assignments |
| Hidden-policy preparation | 3.205 s | Build and write exact single-hand numerator table |

The direct oracle settles both wagers against every dealer pair. The range oracle groups dealer scores on each completed board by qualification and by both showdown thresholds, then settles one representative per populated range. The completed-board component caches sorted dealer scores, uses per-card counts and restores pairs subtracted twice. Its 1,070,190 queries represent 966,381,570 valid dealer assignments. Reduced-deck tests compare all joint payoff and outcome cells against direct enumeration.

At the measured conditional rate, even dividing the 28.1 billion concrete states by the maximum suit and seat symmetry factor of 48 leaves about **585 million** states. Solving each independently would take roughly **4.4 days on 16 ideal workers** before storage and scheduling costs. The completed-board kernel amortizes scores across states. A global optimizer using that kernel also has to aggregate results back to all ten flop histories per completed board, combine weighted states and choose actions only after summing each entire conditional distribution. The published run uses the plan’s sampled fallback with exact counting inside each sampled state.

## Simulation throughput and parity

The baseline settled each scenario independently on common scores. The current build reuses per-hand settlements across scenarios. Timings cover the simulation loop. The baseline ran via `simulate`. The current run used `report`, with Release CTest overlapping the early benchmark and simulation stages.

| Rounds | Baseline seconds | Current seconds | Current rounds/s |
| ---: | ---: | ---: | ---: |
| 1,000,000 | 9.420 | 10.539 | 94,889 |
| 10,000,000 | 96.607 | 97.407 | 102,662 |

The 10M comparison measured less than a 1% difference. This run establishes simulation result parity and a **2.40×** exact-oracle speedup. The simulator still scores up to 192 excluded completions per near-threshold hand. The 8,192-state exact benchmark took **10.448 s** with 16 workers. Peak working sets were **116.7 MiB** for the baseline 10M simulator and **117.5 MiB** observed for the current report process. Baseline launch, policy read and output together added about **0.16 s** over the timed simulation.

## Policy artifact

`two-hand-holdem-hidden-numerators-v1` stores a dense 22,100 × 1,326 table of little-endian 32-bit entries with an integrity check. Valid cells describe distinct hole and flop cards. Header metadata records rules, visibility, tie-break, table layout, blocker draw count, decision margin and seed. The production artifact is 117,218,609 bytes.

SHA-256 of the artifact used for the published runs

```text
19430c2c81ea01487733937354b3a21994ba83e5f94eb0d7300dfbec241ccfe0
```

Generate it with the commands in the [project README](../README.md).
