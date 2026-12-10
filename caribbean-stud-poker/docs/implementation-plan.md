# Caribbean Stud Poker CMake implementation plan

Implement a C++20 research tool for the [Evolution ruleset](rules.md). Deliver an exact optimal decision policy, exact and seeded Monte Carlo comparisons, and a report that explains the casino edge and the value of the dealer upcard. The main game and fixed 5+1 Bonus are in scope. Progressive Jackpot EV requires its own inputs and model.

## Phase 1 — CMake scaffold and data model

1. Add `add_subdirectory(caribbean-stud-poker)` at the repository root. Use the existing CMake 3.22 minimum, C++20 configuration, root CTest setup and Debug/Release presets.
2. Add a `caribbean_stud_poker_rules` library, a `caribbean_stud_poker` CLI and test targets guarded by `BUILD_TESTING`. Keep rules and analysis in the library and CLI parsing/report formatting at the executable boundary.
3. Represent each card as a unique ID, five-card hands as sets of distinct cards, and the dealer upcard separately from four hidden cards. Give a policy only the visible decision state. Use an explicit ruleset ID and keep payout tables separate from rank comparison.
4. Reuse deck indexing, combinatorics or report utilities from Three Card Poker where the existing interface fits. Keep the two hand-rank orders and settlement rules game-specific. Avoid a shared-library refactor until there is concrete reuse.
5. Register tests as `caribbean_stud_poker.*` with `unit`, `smoke` or `slow` labels. Use CMake test drivers and `$<TARGET_FILE:caribbean_stud_poker>` to resolve executable paths across single- and multi-config generators.

**Gate.** Configure and build Debug and Release. Run CLI help and card/deal validation tests. Run existing Three Card Poker tests to verify integration.

## Phase 2 — Evaluation, settlement and combinatorial oracles

1. Implement a readable five-card evaluator with a total rank order and category-specific kicker comparisons. Evaluate best-of-six for 5+1 Bonus by omitting one card at a time.
2. Implement dealer qualification and integer net settlement per one-unit Ante. Return the Ante and Play results separately, plus the total and outcome label. Keep 5+1 Bonus settlement independent of the main decision.
3. Unit-test every rank and tie-break path, wheel vs. six-high straight, flush vs. straight, suit-neutral ties, qualification boundaries, settlement precedence, payout tiers, and a Bonus upgrade using the upcard. Test invalid and overlapping cards at public input boundaries.
4. Exhaustively enumerate five-card category counts and check them against the table below. Enumerate six-card Bonus categories once per unordered six-card set, independently of the main solver. Cross-check with direct player-hand-plus-upcard samples and compare every tier with published combinatorial counts.

| Five-card category | Reference count |
| --- | ---: |
| High card | 1,302,540 |
| One pair | 1,098,240 |
| Two pair | 123,552 |
| Three of a kind | 54,912 |
| Straight | 10,200 |
| Flush | 5,108 |
| Full house | 3,744 |
| Four of a kind | 624 |
| Other straight flush | 36 |
| Royal flush | 4 |
| **Total** | **2,598,960** |

For the Bonus, each unordered six-card set occurs in exactly six visible states, one for each possible upcard. Therefore weighing the **20,358,520** unordered sets equally gives the same Bonus distribution as weighing the **122,151,120** visible states equally. The published counts and Evolution paytable imply approximately **8.561408%** house edge per Bonus wager. [Wizard of Odds 5+1 Bonus analysis](https://wizardofodds.com/games/caribbean-stud-poker/)

**Gate.** All rules tests and complete five-card histogram pass. The six-card Bonus histogram reconciles to the full count and its exact EV rounds to the published RTP.

## Phase 3 — Exact strategy and house edge

### Count the decision states

Use `C(n,k)` for the number of unordered `k`-card subsets from `n` cards.

| Quantity | Formula | Count |
| --- | --- | ---: |
| Player hands | `C(52,5)` | 2,598,960 |
| Visible states | `C(52,5) × 47` | 122,151,120 |
| Dealer completions for one visible state | `C(46,4)` | 163,185 |
| Full deals with a distinguished dealer upcard | `C(52,5) × 47 × C(46,4)` | 19,933,230,517,200 |

Each visible state occurs equally often and has the same number of equally likely dealer completions. A complete dealer five-card hand has five possible upcards. Use this multiplicity to cross-check the deal denominator and to validate EV when the policy ignores the upcard.

### Build a reference oracle and a scalable exact counter

1. For a fixed visible state, brute-force the four hidden dealer cards from the 46 unseen cards. Return counts `N` for dealer nonqualification, `W` for qualifying player wins, `T` for qualifying ties, and `L` for qualifying player losses. Retain the oracle for single-hand CLI queries, reduced-deck exhaustive tests and sampled full-deck parity.
2. Build the production counter using rank sweeps and inclusion-exclusion. For a fixed upcard `u`, enumerate each dealer hand containing `u` once. Sort by hand rank and sweep dealer hands in rank order. When adding a dealer hand, increment the counter for each subset of its four hidden cards, including the empty subset.
3. To count hands in a rank prefix that avoid the player's five cards `P`, sum `(-1)^|S| × count[S]` over subsets `S` of `P` of size at most four. The size-five term is zero because the dealer has only four hidden cards. Use separate prefix boundaries for nonqualification, qualifying ranks strictly below the player's rank, and qualifying ranks equal to it. If the player's rank is below qualification, all qualifying dealers beat it. Derive `L` by subtraction and assert `N + W + T + L = 163185`.
4. Start with concrete inputs. For scaling, process one upcard at a time and index subset counters by combination rank or another verified dense key. A proven suit symmetry can reduce the 52 upcards to 13 representatives with weight four. Apply the same suit permutation to **both** the player cards and the upcard. When the best upcard-blind action needs all 47 upcards for one player hand, recover every concrete state's counts through the same map or accumulate the appropriately mapped counts before choosing.
5. Use signed 64-bit arithmetic for net sums and inclusion-exclusion intermediates. Use checked arithmetic or a wider accumulator for merged second moments if needed. Keep comparison and exact report numerators integral and round only when formatting output. For example, the full deal count times the maximum main payoff of 201 is below the signed 64-bit limit.

### Solve and compare policies

For Play payout multiplier `m` and `D = 163185`, use:

```text
play_sum = N + (1 + 2*m)*W - 3*L
play_ev = play_sum / D
fold_ev = -1
```

Choose Play when `play_sum > -D`, otherwise choose Fold. Record equality states and use Fold as the deterministic tie-break. The larger conditional EV maximizes unconditional EV because each decision affects only that state. Randomizing between the two actions gives a weighted average of their EVs.

Compare these policies on the same deals:

- **Exact with upcard.** Compare Play and Fold for each concrete visible state.
- **Exact without upcard.** Sum Play returns across all 47 eligible upcards for each concrete player hand before choosing one action for that hand. This isolates the EV gained from seeing the upcard.
- **Simple upcard-aware rule.** Implement the [Wizard of Odds heuristic](https://wizardofodds.com/games/caribbean-stud-poker/#strategy) and evaluate it using Evolution payouts. Record which decisions differ from exact and their EV cost.
- **Pair or better.** Use as a low-complexity baseline. Fold-all gives a control EV of −1.

Diagnose the edge by summing contributions from folds, dealer failures to qualify, qualifying wins, qualifying losses and ties. For each policy report:

```text
player_ev_per_ante = sum(net_main_profit_in_ante_units) / deal_count
house_edge_per_ante = -player_ev_per_ante
average_main_stake = 1 + 2 * play_rate
house_edge_per_total_main_stake = -player_ev_per_ante / average_main_stake
```

Report the Bonus separately per Bonus unit. Any combined scenario must specify side stake sizes and divide total expected loss by total expected stakes. Compare policies by EV per original Ante. The ratio per total stake uses a policy-dependent denominator.

**Gate.** Match the brute-force oracle for every state of a tractable reduced deck and stratified full-deck fixtures, including borderline ace-king hands, ties and suit renamings. Verify exact deal counts, outcome totals, policy ordering, and the decomposition of EV. Compare rounded main RTPs against Evolution's 96.30% per Ante and 98.19% per total main stake. Investigate discrepancies before publishing. The standard U.S. 5.224% benchmark uses a different Play paytable and applies only if that ruleset is evaluated separately. [Evolution RTP](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=134) · [U.S. raise paytable benchmark](https://wizardofodds.com/games/caribbean-stud-poker/)

## Phase 4 — Seeded Monte Carlo

1. Sample ten distinct cards using a partial Fisher–Yates shuffle or an equivalent uniform sampler. Assign five to the player, one to the dealer upcard and four to the hidden cards. Use a documented seeded RNG and unbiased bounded draws. Keep one serial reference stream and document whether worker counts preserve its deal stream.
2. Reuse the Phase 2 settlement code and read the optimal-action table produced by Phase 3. Include the ruleset ID, format version and an integrity check in the table. Reject incompatible policy data. Evaluate baseline policies on the same deals so differences can use paired estimates.
3. Count folds, played nonqualifiers, qualifying wins/losses/ties, all-round profit signs, hand categories and Bonus categories. Record EV, variance, standard error and 95% confidence intervals. For total-stake edge, account for the correlation between per-round profit and stake, for example with a delta-method interval. Include counts alongside rare-event rates.
4. Run seed `42` at **10,000** rounds for CLI smoke and **1,000,000** and **10,000,000** rounds for the report. Assess simulation deviations in standard errors and show interval coverage against exact EV. Use deterministic fixtures and a documented tolerance for tests. A nominal 95% interval can miss the exact value even when the sampler is correct.

**Gate.** Same seed and stream configuration reproduce integer results. Unit-test deal validity, seed handling, count reconciliation and fixed-seed fixture parity. The 10k run passes CTest. Review 1M and 10M estimates against exact results, including the contribution and sampling noise of rare Bonus payouts.

## Phase 5 — Profile and optimize

1. Record a Release baseline for the single-state oracle, complete exact counter, and 1M/10M simulation. Record compiler, machine, worker count, seed, wall time, peak memory and throughput. Use the same settings before and after each change.
2. Profile evaluation, subset-key computation, upcard sweeps, policy lookup and deal sampling. Optimize measured hotspots with cached five-card evaluations, dense storage or deterministic parallel work over upcards or deal ranges. Report setup costs separately when they affect comparisons.
3. If exact suit canonicalization reduces the work, verify each state's representative and multiplicity, then compare all affected counts and integer sums. Use coarse hand buckets for report summaries or explicit approximate-policy experiments. Ace-king ranks alone discard card removal, suit patterns and the dealer upcard.

**Gate.** Require exact equality of outcome counts, payoff sums and actions for optimized exact paths. Require identical simulation integer totals when the same sampled deals are used. Publish before/after timings and any memory trade-offs.

## Phase 6 — Export and research report

1. Expose `exact`, `simulate` and `report` CLI commands. Write versioned JSON for full run metadata and stable CSV tables for metrics and hand frequencies. Include ruleset, method, policy, seed, round or deal counts, revision, payout assumptions and units. Export exact numerators and denominators alongside decimal values.
2. Generate `docs/report.md` from the same results. Include a strategy comparison, exact vs. simulated outcome and hand-frequency tables, player EV and both main-game edge denominators, and the separate Bonus EV. Label all-round profit rates and qualifying-showdown win rates with their denominators. Show the difference in EV between policies with and without the upcard and examples where changing only the legal upcard changes the exact decision, if the solver finds such states.
3. Summarize which settlements account for the casino edge and how much the simple rule gives up. Cite the published paytables and RTPs. Include the commands used and link to benchmark results. If adding a bankroll chart, use three units as the minimum balance to start a round with a one-unit Ante and no side bets.
4. Test JSON/CSV parsing, column and schema stability, repeated export parity, invalid output paths and consistency across Markdown, JSON and CSV. Compare any checked-in report to a regenerated run with the recorded parameters.

**Gate.** Fast tests pass in Debug and Release, slow and report tests pass in Release, and the published report can be regenerated from a clean build.

## Planned verification commands

Run from the repository root after implementation. The fast lane excludes any test with the `slow` label, including tests also labelled `smoke`.

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug -C Debug -LE slow --output-on-failure

cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure
```

The proposed CLI invocations below use `caribbean_stud_poker` for the built executable. Use the build's actual executable path on Windows and the configured platform.

```text
caribbean_stud_poker exact --policy-out out/caribbean-policy.bin
caribbean_stud_poker simulate --policy-file out/caribbean-policy.bin --rounds 10000 --seed 42
caribbean_stud_poker simulate --policy-file out/caribbean-policy.bin --rounds 1000000 --seed 42
caribbean_stud_poker simulate --policy-file out/caribbean-policy.bin --rounds 10000000 --seed 42
caribbean_stud_poker report --policy-file out/caribbean-policy.bin --seed 42 --output-dir out/caribbean-report
```
