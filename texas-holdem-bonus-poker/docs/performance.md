# Performance and result parity

Windows 11 x64, AMD Ryzen 9 9950X3D, MSVC 19.51.36263.0, CMake Release defaults (`/O2 /Ob2 /DNDEBUG`). Exact enumeration used eight workers. Simulation used one worker with seed 42. Each row is the median of three alternating runs of the Phase 4 baseline (`631e359`) and optimized builds.

| Workload | Before wall | After wall | Wall speedup | Before peak working set | After peak working set |
| --- | ---: | ---: | ---: | ---: | ---: |
| Fixed turn, 45,540 completions | 5.33 ms | 5.33 ms | 1.00× | 5.09 MiB | 5.08 MiB |
| Fixed flop, all legal hole pairs | 40.91 ms | 25.81 ms | 1.58× | 5.78 MiB | 5.79 MiB |
| Full preflop and whole-game solve, all 169 classes | 9.72 s | 6.40 s | 1.52× | 35.06 MiB | 35.21 MiB |
| 10M simulation, exact policy loaded from disk | 3.01 s | 2.51 s | 1.20× | 25.65 MiB | 25.66 MiB |

The fixed turn runs the direct enumerator and is dominated by process startup at this precision. The exact solver's internal time fell from 9.439 s to 6.112 s, or from 5.89 to 9.10 trillion weighted deals per second. These are represented deal histories. The solver counts groups of dealer pairs at once. The 10M replay loop improved from 2.801 s to 2.297 s, or from 3.57 to 4.35 million simulated deals per second.

## Profile samples

On the optimized `As Ad / 2c 3c 4c` flop, board and pair scoring took 12.93 ms, score ordering 4.18 ms, and disjoint-dealer counting and turn aggregation 4.68 ms. The full exact run spent about 0.29 s outside its internal solver timer, including process startup and JSON, CSV, and binary policy export.

Over 9,766 sampled rounds from the optimized 10M replay, timers recorded 0.520 ms for dealing, 1.269 ms for policy lookups, 0.496 ms for hand evaluation, and 0.587 ms for settlement and statistical updates. These short sampled intervals include clock overhead and should be used to compare where work concentrates. Policy artifact loading took 0.220 s during that profiled run.

## Changes and parity

The exact solver sorts the three populated bytes of each score using reusable radix scratch space. It keeps the conditional turn aggregates for one flop partition per worker. The simulator makes one preflop policy lookup per deal, shares settlement between frozen and reoptimized variants, and specializes the nine shuffle bounds while preserving the rejection rule and RNG calls.

The benchmark verified matching fixed-turn and fixed-flop text, identical 169-hand CSV and policy bytes, exact JSON integer count parity, and seeded 10M totals and interval parity for all policies. The 10k CTest also checks seed replay and fixed counts. The additional paired second moment in the optimized export is checked against its derived interval during report generation.

## Reproduce

Build the Phase 4 baseline from `631e359` and this phase in Release. Pass their executable paths to the benchmark tool.

```powershell
python -B texas-holdem-bonus-poker/tools/benchmark.py $before $after out/thbp-benchmark
& $after flop As Ad 2c 3c 4c profile
& $after simulate out/thbp-benchmark/after-0/exact/policy.bin 10000000 42 out/thbp-profile profile
```
