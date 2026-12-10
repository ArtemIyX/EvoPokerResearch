# Casino Hold’em performance benchmarks

[Exact results](exact-results.md) · [Build and reproduce](../README.md#build-and-reproduce)

Windows Release build, Visual Studio 18 (MSVC), AMD Ryzen 9 9950X3D, 16 solver workers and one simulation worker. Each row is a single local measurement with native process wall time and peak resident memory sampled every 10 ms. Simulation includes policy-file loading, uses seed 42, and writes console output without report generation. Exact enumeration includes policy generation and writing.

| Run | Before wall | After wall | Before peak MiB | After peak MiB |
| --- | ---: | ---: | ---: | ---: |
| Full exact, comparison sort to radix sort | 4.8205 s | 3.2581 s | 38.44 | 38.92 |
| 1M simulation, linear payoff lookup to direct indexing | 0.2653 s | 0.2504 s | 32.95 | 32.86 |
| 10M simulation, linear payoff lookup to direct indexing | 1.9908 s | 1.9411 s | 32.84 | 32.86 |

The full solver's internal time was **4.7373 s** with comparison sort and **3.1715 s** with radix sort. For a representative Q♠ J♠ 2♦ flop, instrumentation measured **14.88 ms** scoring, **15.50 ms** sorting and **4.04 ms** counting with comparison sort. Radix sort lowered sorting to **5.63 ms** with scoring and counting at **14.86 ms** and **4.12 ms**. The optimization sorts packed 24-bit score keys with three stable byte passes. The representative conditional brute-force oracle for A♠ K♠ on that flop took **0.1173 s** wall time and **4.73 MiB** peak resident memory.

The solver processed about **8.19 million represented visible states per second** with the optimized sort. The 10M simulation's internal loop fell from **1.9267 s** to **1.8726 s**, about **5.34 million rounds per second**. The linear lookup is available at `a8e19c4`. Commit `05f053f` adds direct indexing. Treat small wall-time differences as local observations. The exact artifact digest matched byte-for-byte, all exact result counters matched, and same-stream simulations matched after excluding timing lines for both production sizes. The reduced-deck test compares every state against the brute-force oracle and both sorting paths.

```powershell
$holdem = './out/release/casino-holdem/Release/casino_holdem.exe'
& $holdem profile-flop Qs Js 2d --baseline
& $holdem profile-flop Qs Js 2d
& $holdem exact --workers 16 --baseline --policy-out out/holdem-compare.bin
& $holdem exact --workers 16 --policy-out out/holdem-radix.bin
```
