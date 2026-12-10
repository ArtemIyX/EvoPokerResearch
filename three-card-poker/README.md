<div align="center">
  <h1>Three Card Poker CLI</h1>
  <p>
    <a href="#build-and-test"><img src="https://img.shields.io/badge/C%2B%2B-20-314F9C" alt="C++20"></a>
    <a href="#build-and-test"><img src="https://img.shields.io/badge/CMake-3.22%2B-3D5277" alt="CMake 3.22 or newer"></a>
    <a href="docs/report.md"><img src="https://img.shields.io/badge/Report-10M_rounds-08766B" alt="Report based on 10 million simulated rounds"></a>
    <a href="docs/rules.md"><img src="https://img.shields.io/badge/GAMBLING-9F2732" alt="Gambling game"></a>
    <a href="docs/README.md#why-the-casino-has-an-edge"><img src="https://img.shields.io/badge/CASINO_EDGE-3.372981%25_of_Ante-9E581C" alt="Casino edge from exact enumeration, 3.372981 percent per Ante"></a>
  </p>
  <p>
    <a href="docs/README.md">Research conclusions</a> &middot;
    <a href="docs/rules.md">Rules</a> &middot;
    <a href="docs/report.md">Report</a> &middot;
    <a href="docs/performance-benchmarks.md">Benchmarks</a>
  </p>
</div>

## Build and test

Install CMake 3.22 or newer and a C++20 toolchain. On Windows, use a CMake version that recognizes your installed Visual Studio version.

Run the following from the repository root.

```text
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Use the `release` preset for an optimized build. Both presets place build outputs under `out/`. The smoke test runs `three_card_poker --help` and checks its exit code, stdout, and stderr.

With the Visual Studio generator, run the Debug executable directly from the repository root.

```powershell
.\out\debug\three-card-poker\Debug\three_card_poker.exe --help
```

With a single-configuration generator, the executable is directly under `out/debug/three-card-poker/`.

## Rules library

Link against the `three_card_poker_rules` CMake target. Include `three_card_poker/hand_evaluation.hpp` to score hands and `three_card_poker/settlement.hpp` to settle a completed deal given the player's chosen action. Compare scores directly within the same hand size. A larger score outranks a smaller one.

Cards use IDs `suit * 13 + rank - 2` with suits 0–3 and ranks 2–14. The settlement API takes whole-unit stakes and returns committed stake and signed net per wager. Ante Bonus pays net profit with zero additional stake. A zero side-bet stake disables that wager.

Run the `unit` CTest label to check hand scoring, payouts, and the exhaustive three-card frequency table. See [Evolution Three Card Poker rules](docs/rules.md) for the rankings and paytables.

## Exact analysis

Build the Release preset and run the CLI commands below. On Windows with the Visual Studio generator, use `.\out\release\three-card-poker\Release\three_card_poker.exe` as the executable.

```text
three_card_poker solve --objective main-ev
three_card_poker exact --policy q64 --wagers all
```

`solve` compares the best Play/Fold action for every player hand with the Q–6–4 strategy. For each concrete hand, it averages Play net over the 18,424 possible dealer hands and compares it with a Fold net of −1 Ante unit. The solver chooses Fold on exact indifference. The analysis assumes a fair 52-card deck and no information about the dealer's cards at decision time.

`exact` reports the selected policy's main wager and includes the side bets when given `--wagers all`. Main-game edge per Ante uses one Ante unit for every round. Edge per unit staked also counts the additional Play wager. Side-bet edge uses the stake of the named side bet.

Run `ctest --preset release -L slow` for the full enumeration and exact CLI regression tests. Run `ctest --preset debug -LE slow` for the fast suite.

### Verified Evolution baseline

The exact solver agreed with Q–6–4 on all 22,100 player hands. It found no hand with equal Play and Fold EV. Both policies play 14,900 hands (67.420814%) and win 51.503889% of qualifying showdowns, counting ties in that denominator.

| Wager | Equally likely outcomes | Net sum (units) | Player EV (units per round) | House edge on initial wager |
| --- | ---: | ---: | ---: | ---: |
| Main game (either policy) | 407,170,400 | −13,733,780 | −0.033729809 | 3.372981% |
| Pair Plus | 22,100 | −992 | −0.044886878 | 4.488688% |
| 6 Card Bonus | 20,358,520 | −1,742,976 | −0.085614082 | 8.561408% |

The main game commits 681,688,000 units across all assignments, so its edge per unit staked is **2.014672%**. Each side-bet row assumes a one-unit stake. The 6 Card Bonus counts each six-card set once because all 20 ways to split it between player and dealer pay the same amount.

[Independent main-game outcome counts](https://wizardofodds.com/games/three-card-poker/) · [Evolution paytables and rounded RTP](https://cdpdf.hollywoodbets.net/GAMERULES/EvolutionGameRules30122024.pdf#page=165)

## Conclusions

**The house edge comes from the payout rules, even with a fair shuffle and optimal play.** Under Q–6–4, the player wins 51.50% of qualifying showdowns. Those showdowns account for only 46.42% of all deals. The player folds on 32.58% of deals and gives up one Ante each time. The remaining deals are plays against a nonqualifying dealer, which pay the Ante and return the Play stake. [Settlement rules](docs/rules.md#main-wager-settlement) · [Exact outcome counts](docs/report.md#main-outcomes)

| Source of main-game net | Player EV per round, in Ante units |
| --- | ---: |
| Ante lost on folds | −0.325792 |
| Ante wins against nonqualifying dealers | +0.209970 |
| Qualifying showdown wins and losses at two units each, before bonuses | +0.029241 |
| Ante Bonus | +0.052851 |
| **Total** | **−0.033730** |

Dealer nonqualification, the player's advantage at qualifying showdowns, and the Ante Bonus offset most of the cost of folding. The remaining loss is **3.37 units per 100 units of Ante**. Those same 100 rounds commit about 167.42 units after including Play, so the loss is **2.01% of all main-game money staked**. Both percentages describe the same expected loss on different stake bases.

### Why Q-6-4 is optimal

Play any hand ranked at least as high as queen-six-four high card. Compare high-card hands by their three ranks in order. The strategy always plays a pair or better. All three cards count when classifying the hand, so suited Q–6–3 is a flush and would be played.

The examples below use three different suits. Play EV includes the dealer qualification rule and averages the net payout over every possible dealer hand.

| Player hand | Play EV (Ante units) | Fold EV (Ante units) | Best action |
| --- | ---: | ---: | --- |
| Q♣ 6♦ 3♥ | −1.002551 | −1.000000 | Fold |
| Q♣ 6♦ 4♥ | −0.993378 | −1.000000 | Play |

For each of the 22,100 concrete player hands, the solver evaluated Play against all 18,424 possible dealer hands and compared it with folding for a known one-unit loss. At a given hand, any randomized Play/Fold strategy produces a weighted average of those two action values. That average can at most equal the higher value. Choosing the higher-value action on every hand therefore maximizes overall EV under these rules. Q–6–4 matched that choice on every hand, with zero equal-EV decisions. [Exact strategy comparison](docs/report.md#exact-strategy-comparison)

### Side bets and simulation

**Side-bet payouts also leave a house edge.** Pair Plus hits on 25.61% of hands and has a 4.49% edge. The 6 Card Bonus hits on 7.28% of deals and has an 8.56% edge. Its 1,000:1 royal flush occurs on about one in 108,290 six-card sets. Weighting every payout by its frequency gives a negative player EV for both side bets, regardless of the Play/Fold decision. [Paytables](docs/rules.md#ante-bonus-and-pair-plus) · [Exact wager economics](docs/report.md#wager-economics)

The 10-million-round run estimated a 3.30% edge per Ante. Its approximate 95% interval, 3.20%–3.40%, contains the exact 3.37% edge. The enumeration establishes the long-run value for the modeled rules. The simulation shows how a finite sample varies around it. [Exact versus simulated results](docs/report.md)

### Report charts

<div align="center">
  <p>
    <a href="docs/report.md#wager-economics"><img src="docs/images/house-edge.png" width="800" alt="Exact and simulated house edge for the main game, Pair Plus, the 6 Card Bonus, and all wagers combined"></a>
  </p>
  <p>
    <a href="docs/report.md#player-hand-frequencies"><img src="docs/images/hand-frequencies.png" width="800" alt="Exact and simulated frequencies for high card, pair, flush, straight, three of a kind, and straight flush"></a>
  </p>
</div>

## Seeded simulation

```text
three_card_poker simulate --rounds 10000 --seed 42 --policy q64
three_card_poker simulate --rounds 1000000 --seed 42 --policy q64 --wagers all --compare-exact
three_card_poker simulate --rounds 10000000 --seed 42 --policy q64 --wagers all --compare-exact
```

Supply a round count from 1 to 1,000,000,000 and an unsigned 64-bit seed. Each round draws six cards with a partial Fisher–Yates shuffle. The `mt19937_64` engine and rejection-based bounds give identical deals for the same seed across builds. `--compare` accepts a second policy and reports the paired EV difference on those deals. Available policies are `q64`, `always-fold`, `always-play`, and `dealer-mimic`. `--compare-exact` uses the exact Q–6–4 baseline and leaves exact runtime out of simulation throughput. EV intervals are unavailable when there are fewer than two rounds or sampled payoffs have zero observed variance.

See [seeded simulation results](docs/simulation-results.md) for the runs, intervals, and differences from the exact house edge.

## Performance and parity

The default exact solver uses a dealer score index. The default simulator uses a three-card score cache and can settle independent chunks in parallel while one producer preserves the original RNG sequence. Use `--workers N` to request up to 64 evaluation workers. Single-worker mode remains the default.

```text
three_card_poker exact --wagers all --reference
three_card_poker simulate --rounds 10000000 --seed 42 --wagers all --reference
three_card_poker simulate --rounds 10000000 --seed 42 --wagers all --workers 4
ctest --preset release -R parity
```

`--reference` runs the direct evaluator and requires one simulation worker. See [performance benchmarks](docs/performance-benchmarks.md) for timings, cache costs, and parity checks.

## Reports and exports

Build the Release preset, then run one of these commands with an executable path appropriate for the generator.

```text
three_card_poker report --rounds 10000000 --seed 42 --workers 4 --format markdown
three_card_poker report --rounds 10000000 --seed 42 --workers 4 --format json
three_card_poker report --rounds 10000000 --seed 42 --workers 4 --format csv
```

The `report` command compares exact counts with seeded Q–6–4 simulation and includes both optional wagers at one unit each. It writes one format to standard output. Redirect stdout to save a file. Use a shell that preserves stdout encoding when redirecting JSON or CSV. The code revision comes from Git at build time. Tracked changes add a `-dirty` suffix, and builds without available Git metadata use `unknown`. Use `--revision ID` to supply provenance for an archived source build.

JSON schema version 1 includes metadata, outcomes, hand frequencies, economics, and exact strategy comparison. A seed is a decimal string so every unsigned 64-bit value survives JSON readers that use floating-point numbers. Rates and rate intervals are fractions, edge and RTP fields with `_percent` are percentages, and deltas with `_pp` are percentage points. CSV uses long-form metric rows with the same units. Its columns are `section,id,label,mode,population,metric,value,ci95_lower,ci95_upper,count,denominator`. JSON `null` and empty CSV cells represent unavailable values.

See the generated [Three Card Poker report](docs/report.md) for the 10M-round baseline.
