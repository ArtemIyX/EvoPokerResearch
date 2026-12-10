# Three Card Poker performance benchmarks

## Profile and changes

The Phase 4 baseline (`24b66bb`) took about 0.899 s for exact main analysis and 5.435 s for exact 6 Card Bonus enumeration. In a separate instrumented batch of 1M pregenerated deals, the main-only scoring and settlement loop took 0.072 s and the all-wager loop took 0.532 s. Generating those deals took 0.030 s. These stage timings identify the cost of repeating the five-card evaluator for each six-card hand.

- **Exact main.** Index qualifying dealer scores globally, by card, and by card pair. Inclusion–exclusion removes dealer hands that share cards with the player. The index preserves concrete hands and supports alternate decks. An isolated Release parity run measured about 0.010 s indexed versus 0.915 s for the direct scan.
- **Hand evaluation.** Cache 22,100 three-card scores by sorted card IDs. Cache one payout category byte for each of the 2,598,960 five-card combinations. A six-card payout checks six entries from that table. On a separate cache-only benchmark, the median fell from 5.361 s to 0.508 s warm, with 0.124 s median initialization. Short all-wager simulations score the six-card bonus directly below 300,000 rounds. In fresh processes the table was still slower at 250K rounds and faster at 500K.
- **Monte Carlo.** Use one producer for the original `mt19937_64` stream. Workers settle bounded chunks of 8,192 deals, then reduce exact integer counts and payout moments. The same seed gives the same deals and results at every worker count.

## Before and after

AMD Ryzen 9 9950X3D, 16 cores and 32 logical processors, Windows build 26300, MSVC 19.51 Release. Timings are medians of three trials per configuration in fresh processes. Baseline and optimized runs were interleaved, with order reversed on the middle trial. Exact timings cover the whole CLI process. Monte Carlo timings cover dealing, cache initialization, settlement, and statistics, with Q–6–4, seed `42`, and 10M rounds per trial.

| Exact workload | Before | After | Speedup |
| --- | ---: | ---: | ---: |
| Main game, 407,170,400 assignments | 0.898715 s | 0.015813 s | 56.83× |
| Main game and both side wagers | 6.315648 s | 0.500989 s | 12.61× |

| Monte Carlo mode | Workers | Main-only time | Main-only rounds/s | All-wager time | All-wager rounds/s |
| --- | ---: | ---: | ---: | ---: | ---: |
| Before | 1 | 1.084099 s | 9.22M | 5.654290 s | 1.77M |
| After | 1 | 0.785845 s | 12.73M | 1.288995 s | 7.76M |
| After | 2 | 0.435012 s | 22.99M | 0.567570 s | 17.62M |
| After | 4 | 0.450392 s | 22.20M | 0.565257 s | 17.69M |
| After | 8 | 0.455597 s | 21.95M | 0.580661 s | 17.22M |

The best observed medians were **2.49×** faster for main-only simulation with two workers and **10.00×** faster for all-wager simulation with four workers. Two and four workers were nearly equal for all wagers. Additional workers gave no throughput gain on these workloads.

## Result parity

- Exact main parity covers each of the 22,100 Play/Fold decisions, its conditional Play sum, both policy summaries, and payoff histograms. Side-bet parity covers the full 6 Card Bonus histogram. A separate cache check matched the reference payout on each of the 20,358,520 six-card sets.
- The four benchmark workloads produced identical result output before and after, after removing timing and execution-mode metadata. This includes the 10M seed-42 main net of −330,095 units and all-wager net of −1,615,746 units.
- CTest compares all seeded wager moments, event counts, and paired differences with the reference at one, two, and four workers. A separate 1M-round all-wager run comparing Q–6–4 with dealer mimic matched the reference CLI output at four workers.

Build both revisions in Release. Run `exact --wagers main` and `exact --wagers all` for the exact cases. Run `simulate --rounds 10000000 --seed 42 --policy q64 --wagers main` and its `--wagers all` counterpart for simulation. On the optimized build, repeat simulation with `--workers 1`, `2`, `4`, and `8`. Use `--reference` on the optimized executable to check the direct path. See the [README](../README.md) for executable paths.
