# Ultimate Texas Hold’em performance benchmarks

[Exact results](exact-results.md) · [Seeded simulation](simulation-results.md)

The **10M-round simulation fell from 12.847 s to 2.031 s end to end (6.33×)**. The simulation loop itself went from 5.953 s to 1.447 s. Full cold exact enumeration improved from **17.931 s to 16.558 s**, and reopening a complete exact run improved from **6.935 s to 0.960 s**. All exact and seeded results matched.

## Release workloads

Windows x64, AMD Ryzen 9 9950X3D, MSVC 19.51.36263 Release. The baseline executable was built from `1b2ab57` and the optimized executable from `d6d8642`. Exact and simulation workloads used 16 workers. Simulations shared seed 42. Each cold run generated all 1,755 partitions over 27,813,810,024,000 weighted deal histories. The resume run opened and validated a complete artifact, merged all results and rewrote its CSVs. The AKs query loaded the exact artifact and returned the complete 83,902,896,000-deal class result.

| Workload | Before | After | Speedup | Peak working set before → after |
| --- | ---: | ---: | ---: | ---: |
| Full exact solve, including partition writes | 17.931 s | 16.558 s | 1.08× | 67.4 → 68.6 MiB |
| Full exact resume and export | 6.935 s | 0.960 s | 7.22× | 10.8 → 10.1 MiB |
| AKs preflop query, including loading | 6.859 s | 0.555 s | 12.35× | 10.7 → 8.4 MiB |
| 1M simulation loop | 0.591 s | 0.147 s | 4.04× | — |
| 1M simulation end to end | 7.609 s | 0.711 s | 10.70× | 10.8 → 9.8 MiB |
| 10M simulation loop | 5.953 s | 1.447 s | 4.11× | — |
| 10M simulation end to end | 12.847 s | 2.031 s | 6.33× | 10.7 → 9.9 MiB |

End-to-end simulation includes process startup, policy loading and output serialization. Simulation times are medians of two observations. The cold solve, resume and class lookup are single observations. Memory is the maximum sampled process peak across the observations for that command. The cold solve used about 1.2 MiB more peak memory. Kernel gains apply to part of the full exact workload, which also aggregates results and writes checkpoints.

## Kernels

The driver was compiled with Clang 23.1.3, `-O3`, and linked to each build’s MSVC Release libraries. These are one-worker medians over three runs per build, alternating variant order. The direct-oracle changes are within run-to-run variation.

| Workload | Before | After | Speedup |
| --- | ---: | ---: | ---: |
| Direct river oracle, 32,768 seeded views | 0.714 s | 0.711 s | ~1.00× |
| Bounded river decision, same views | 0.165 s | 0.027 s | 6.11× |
| Direct flop oracle, 12 calls for one fixed holding | 0.279 s | 0.277 s | ~1.00× |
| Batched flop oracle, 12 calls covering 1,176 holdings each | 0.371 s | 0.294 s | 1.26× |
| Verified policy load, all 1,755 partitions | 7.164 s | 0.588 s | 12.18× |
| Warm flop action lookup, 250,000 seeded views | 0.133 s | 0.012 s | 10.79× |

- **Exact dealer scoring and sorting.** Build the legal card list once per completed board, reuse the first-card suit masks, and collect radix populations in one pass. Across 120 timed flop calls per build on four textures, scoring fell from 15.470 to 11.103 ms per call and sorting from 4.896 to 3.860 ms. Dealer outcome grouping was flat at 7.285 versus 7.258 ms.
- **River decisions in Monte Carlo.** Group unseen cards by rank and membership in the one board suit that can reach a flush with two hole cards. Count each group’s physical multiplicity and apply bounds to the remaining physical pairs. This preserves Fold on an exact EV tie.
- **Suit canonicalization.** Cache a mapping from each concrete flop to its canonical suit representative. At lookup, transform only the two player cards. Suit symmetries that preserve the flop also preserve its exact decision.
- **Policy loading and partition I/O.** Parse numeric tokens directly. Validate checksum, coverage, outcomes, and every payoff bin. Construct payoff maps for exact resume and export. Policy replay and preflop queries use validated scalar totals and stored actions.

## Result parity

The benchmark compared all **1,755** policy and integer aggregate payloads, excluding the build revision envelope. The summary, preflop strategy, payoff and outcome CSVs were byte-identical. All six seeded simulation JSON exports matched after removing build and solver fingerprint metadata. This comparison included all metric rows, including raw counts, stake and payoff totals, interval inputs and derived results. Direct and optimized kernel digests matched on the profiled workloads.

CTest passed **31 Debug fast tests** and **51 Release tests**. Coverage includes exhaustive cached-flop replay on the reduced suit-closed deck, an exact river EV tie, the full exact fixture, and worker-count parity for seeded simulation.

## Reproduce

Archive a Release executable for each revision. The benchmark writes its own complete policy artifact for each build. Use fresh output subdirectories.

```powershell
$bench = 'ultimate-texas-holdem/tools/benchmark.py'
python $bench --exe out/uth-phase5/before/uth.exe --output-dir out/uth-phase5/repro-before --workers 16 --repeats 2
python $bench --exe out/uth-phase5/after/uth.exe --output-dir out/uth-phase5/repro-after --workers 16 --repeats 2 --compare-to out/uth-phase5/repro-before
```

For single-worker kernel measurements, archive the three matching Release libraries for each build under the names below. Run the program three times per variant, alternating which variant runs first.

```powershell
$variant = 'after'
$build = "out/uth-phase5/$variant"
clang++ -O3 -std=c++20 -fms-runtime-lib=dll -Iultimate-texas-holdem/include -Icasino-holdem/include ultimate-texas-holdem/tools/profile_kernels.cpp "$build/uth_rules.lib" "$build/casino_holdem_rules.lib" "$build/caribbean_stud_poker_rules.lib" -o "$build/kernels.exe"
& "$build/kernels.exe" "out/uth-phase5/repro-$variant/exact"
```

Repeat with `$variant = 'before'` to measure the baseline. Use the same compiler and flags for both drivers.
