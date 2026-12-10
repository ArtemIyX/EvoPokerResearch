# Evolution Casino Hold’em implementation plan

**Goal.** Add a C++20 research project to the existing CMake workspace. Independently solve the optimal flop Play/Fold decision, measure the value of seeing the flop, reproduce the exact EV with seeded Monte Carlo, and publish a project README and linked research docs with charts.

**Baseline.** Model the single-hand, uncapped Evolution main game from a fresh 52-card deck. One unit of Ante goes down before the deal. The player sees two hole cards and the three-card flop, then folds or places a two-unit Play wager. The dealer and player both use the same five-card board at settlement. Begin with the main wager so its strategy and edge have a clear interpretation. [Evolution deal rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=100)

## Phase 0 — Pin the rules and benchmarks

1. Create `casino-holdem/docs/rules.md`. Record the operator document, revision, page ranges, game identity, settlement precedence and rule assumptions. Cover ranks, kickers, two hole cards per side, the shared board, one flop decision, and all wager outcomes.
2. Use Evolution's Ante paytable. Royal flush pays 100:1, other straight flush 20:1, quads 10:1, full house 3:1, flush 2:1, and all remaining categories 1:1. Define `a` as the net Ante odds for the player's final score. Fold nets −1. When played, check qualification first. A nonqualifying dealer pays `a` on Ante and returns Play. Against a qualifying dealer, a win nets `a + 2`, a loss nets −3, and a tie nets zero. Qualification starts at a pair of fours. Two pair or better qualifies regardless of rank. [Evolution settlement and paytable](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=104)
3. Track **97.84% published Ante-basis RTP** as a rounded cross-check. Independently reconcile the exhaustive result with the published Pay Table 3 counts, which use matching main-game payouts. Verify whether the external policy uses the same tie-break when comparing Fold count. [Evolution RTP disclosure](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=106) · [Wizard of Odds Pay Table 3](https://wizardofodds.com/games/casino-hold-em/#analysis)
4. Document the optional Bonus and Jumbo 7 separately. Evolution v2.7.4 presents conflicting statements about whether Fold affects the five-card Bonus payout. Its published 93.74% Bonus RTP also differs from the independent 93.5977% RTP for the same listed AA+ odds under unconditional settlement. Capture both benchmark assumptions, verify the live operator rule and paytable before claiming a deployed Bonus edge, and keep an unresolved Bonus outside the main-game results. Record the jackpot's stake, meter, fixed prizes and eligible sharing population before pricing it. [Evolution Bonus rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=100) · [Independent AA+ paytables](https://wizardofodds.com/games/casino-hold-em/#side-bets)

**Gate.** Review the main-game fixture table against the source. Lock a ruleset ID and explicitly record scope and any unresolved optional wager assumptions.

## Phase 1 — CMake, cards and CLI scaffold

1. Add `casino-holdem/` to the root build with `add_subdirectory(casino-holdem)`. Reuse CMake 3.22, C++20 and the root Debug and Release presets. Create `casino_holdem_rules`, the `casino_holdem` CLI and namespaced `casino_holdem.*` CTest targets guarded by `BUILD_TESTING`.
2. Define stable card IDs, a two-card hand, flop, runout, completed board and full deal. Validate card bounds and uniqueness across all nine dealt cards. Expose a distinct decision state containing only the player's two cards and flop. Canonicalize ordering within each unordered role while keeping roles distinct. Represent turn and river order if needed by future variants, then collapse it explicitly for this game's exact count.
3. Review the existing validated card and five-card code in Caribbean Stud. Reuse an existing portable abstraction if it fits. If both projects need a shared target, extract the smallest game-neutral interface in a separate commit and run both existing games' regression tests. Keep paytables and qualification in their own game targets.
4. Add `--help` and `validate-deal` with success and failure exit codes and a clear card input convention. Register `unit`, `smoke` and `slow` tests. Use `$<TARGET_FILE:casino_holdem>` in CMake CLI drivers.

**Gate.** Debug and Release configure and build. CTest validates valid deals, overlaps, bad CLI inputs, and the previous games.

## Phase 2 — Hand evaluation and integer settlement

1. Build a readable best-five-of-seven oracle by evaluating all **21** five-card subsets. Compare exact category and kicker keys. Keep a royal flush distinct for payout. The player may use zero, one or two hole cards.
2. Implement dealer qualification and Ante/Play settlement from one-unit net rules. Distinguish Fold, played nonqualification, qualifying win, loss and tie. Use signed 64-bit totals with documented overflow bounds for stakes, net sums and second moments.
3. Unit-test board-only ties, kicker decisions, suit-neutral equality, wheel and Broadway, flush vs. straight, full house from two trips, quads with a board kicker, pair of threes vs. fours, and two low pairs. Cover payouts for both qualifying wins and nonqualification, a played tie, a player who outranks a nonqualifying dealer, and Fold with no Play stake. Test duplicate and malformed inputs.
4. Validate the seven-card evaluator against published category counts over `C(52,7) = 133,784,560`. Keep selected reference comparisons fast. Run the full category count in Release as a slow or explicit verification target, using an independently parity-tested direct evaluator if the subset oracle is too slow. [Published poker hand frequencies](https://wizardofodds.com/games/poker/)

**Gate.** Exact reference score and integer settlement pass all cases. Category counts reconcile to the complete seven-card space before using an optimized evaluator for research results.

## Phase 3 — Conditional oracle and exact optimal strategy

### Count the sample space

Use unordered sets within each group. Turn and river order has no effect after the flop decision.

| Quantity | Formula | Count |
| --- | --- | ---: |
| Concrete hole hands | `C(52,2)` | 1,326 |
| Flops per hole hand | `C(50,3)` | 19,600 |
| Visible decision states | `C(52,2) × C(50,3)` | 25,989,600 |
| Dealer hands and runouts per visible state | `C(47,2) × C(45,2)` | 1,070,190 |
| Full deals, with flop marked | `C(52,2) × C(50,3) × C(47,2) × C(45,2)` | 27,813,810,024,000 |

Independently derive the same full denominator by choosing a final board, designating one of its ten flops, then assigning player and dealer hole pairs. On complete deals, the dealer and player hole roles are labeled.

### Implement and verify the solver

1. Add `solve` for one concrete `(hole, flop)`. Enumerate every disjoint runout and dealer pair. Return settlement counts, a net-payoff histogram, exact Play numerator, Fold EV, and the chosen action. Mark this brute-force implementation as the oracle for production parity.
2. Prototype a flop-first counter. For each canonical flop and compatible runout, score all **1,081** possible hole pairs on the resulting board once. Sort or bucket these scores. For each player pair `{a,b}`, use cumulative counts by score and qualification to query each dealer outcome range. Subtract the counts containing `a` and `b`, then add back the pair `{a,b}` when it belongs to that range. On a given board, an eligible player pair must have exactly **990** disjoint dealer pairs. Keep exact category payout when accumulating nonqualifiers and player wins across runouts.
3. Canonicalize suits under global relabeling while preserving the hole, flop and runout roles. A possible partition uses **1,755 flop suit classes**. Expand joint visible-state orbits or use correct orbit multiplicities. Account for the residual suit symmetries of each flop when mapping hole cards. Ensure aggregated blind results reconstruct each concrete two-card holding or a proven equivalent orbit. Keep each flop partition's counters independent so workers can reduce exact integers in a stable order.
4. Keep integer net sums until formatting. With `D = 1,070,190`, compare each visible state's Play sum with `−D`. Play only if Play's EV is higher, and record equal-EV states as Fold. Each state contributes separately to overall EV, which is why this rule is optimal. Reconcile all outcomes and net-payoff bins to the denominator for every state and for the complete run.
5. Produce a complete policy artifact for simulations. Include ruleset ID, format version, canonical key layout, counts and integrity check. Test that saving and loading preserve sampled actions. Use partition checkpoints only if needed for a realistic full run, and verify an interrupted/restarted run merges each partition exactly once.
6. Compare optimal flop-aware play with the optimal **hole-only** policy. For each hole hand, aggregate over all 19,600 flops before picking one action. Include always Play, always Fold, and a simple, explicitly specified flop rule as controls. Record policy disagreement, tied states and strategy EV cost. For suited and offsuit examples, preserve the full board suit pattern in the solver. Use the **169 hole-card classes** and board texture groups for summaries and approximate-policy experiments.
7. Report exact net EV per original Ante, house edge per Ante, and edge per total main stakes using `average stake = 1 + 2 × Play rate`. Include outcome contributions, stake and payoff totals, preflop-information value, and examples where changing the flop or suit relationship changes the decision. For a Bonus confirmed as decision-dependent, solve the combined case with the Bonus included in both action payoffs and disclose the combined stake basis.

**Gate.** Exhaustive reduced-deck parity uses the production path. Full-deck fixtures include exact suit rotations, shared-board ties, qualification boundaries, strong made hands, draws and close decisions. Run the full production enumeration and reconcile exact outcome counts and rounded RTP against the matched sources. Investigate discrepancies before labeling the policy or edge exact.

## Phase 4 — Seeded Monte Carlo and production runs

1. Sample nine distinct cards with partial Fisher–Yates and unbiased bounded draws from a documented seeded RNG. Assign player, dealer, flop and runout by fixed positions. Use the Phase 2 rules and Phase 3 policy artifact. Preserve the seed stream or document how worker configuration changes it.
2. Evaluate all policies on the same deals and accumulate paired net differences. Keep integer sums of outcomes, stakes, payoffs, both squares and the payoff–stake product. Report sample variance, standard error, and 95% intervals. Use a ratio delta-method interval for total-stake edge and track rare-payout counts explicitly.
3. Add a deterministic **10,000-round** CLI smoke run with policy-file fixture and seed `42`. Check integer totals and repeatability. Run **1,000,000** and **10,000,000** rounds with seed `42` in Release. Compare EV and both edge denominators against exact results in units, percentages and standard errors. Note shared prefixes and any interval misses. Include outcome and hand frequency parity where exact counts exist.

**Gate.** Test RNG stream fixtures, duplicate-free deals, invalid policy files, count reconciliation, covariance-aware intervals and paired differences. Record all three run results and confirm both policy estimates use the same sampled deals.

## Phase 5 — Profile, optimize and prove parity

1. Record a Release baseline for the conditional oracle, a representative flop partition, the full exact run and both production simulations. Capture toolchain, hardware, worker count, seed, setup time, wall time, peak memory and throughput. Start collecting these timings in Phases 3 and 4 so the baseline survives subsequent edits.
2. Profile evaluation, board enumeration, rank/count sorting, suit canonicalization, policy lookup and RNG. Prioritize measured bottlenecks. Candidate improvements include a direct seven-card evaluator, board-local score reuse, dense combinadic indexes, canonical flop caching and bounded partition parallelism.
3. Validate every exact optimization against reference integers. Compare reduced decks, stratified full-deck states, policy decisions and final integer aggregates. Verify identical simulation aggregates when the deal stream is held fixed. Record any approximate bucket policy's EV loss separately.

**Gate.** Publish before/after benchmarks and memory costs under matching settings. Exact outcomes and policy actions have integer parity. The fast test suite includes focused regression fixtures for changed paths.

## Phase 6 — Export and reproducible research report

1. Add versioned JSON and stable CSV outputs for `exact`, `simulate` and `report`. Export ruleset, revision, policy, seed, equivalents of round/deal counts, original and total stakes, integer payoff sums, rates, units, uncertainty and exact numerators/denominators.
2. Generate `docs/report.md` from the same structured data. Include comparison tables for policies, exact vs. simulated EV, both house-edge denominators, Play rate, qualifying showdown rates, all-round profit signs, hand frequencies and payoff bins. Explain the denominators at each table. Include `docs/exact-results.md`, `docs/simulation-results.md` and `docs/performance-benchmarks.md` as the supporting notes or link to their generated equivalents.
3. Run export tests for schema, escaping, output errors and exact decimal/aggregate parity across formats. Regenerate the report from a clean Release build and the recorded seed. Keep heavyweight result files in `out/` unless they are intended deliverables.

**Gate.** A reviewer can regenerate the report and reconcile it to the exact and seeded runs without manual edits.

## Phase 7 — Project README, docs landing page and charts

1. Add `casino-holdem/README.md` with a centered HTML header, Shields.io images for **C++20**, **CMake**, **GAMBLING**, verified **CASINO EDGE** and the **10M** run. Link to the docs, rules and results. Include exact-summary wording and tested build/CLI commands. Label the edge badge by its Ante denominator and state the reported precision.
2. Add `docs/README.md` as navigation and research conclusions. Explain why this is gambling, why the modeled edge persists under optimal play, what the flop information is worth, and show concrete Play/Fold EV examples. Link the rules, plan, report, simulation and benchmark evidence.
3. Generate readable PNGs under `docs/images/` for exact hand chances, exact net-payoff distribution, and finite bankroll. Label whether frequencies describe player flop hands or final seven-card results. Use the exact main-game payoff histogram for bankroll sampling. Model **10,000 sessions**, each with **100 starting units**, a fixed one-unit Ante, no side wagers, and a maximum of **10,000 rounds**. Stop below **three units** before the next deal and carry the last balance forward. Show example paths, median, 10th–90th percentiles and cumulative stops. Record seed, method and checkpoint table.
4. Check relative links after moving or generating docs, badge URLs, chart readability and alt text. Recheck all headline values against the verified report. Link the same assets from both READMEs where useful.

**Gate.** Both entry points render correctly. Each chart and conclusion traces to the rules, exact results or documented seeded method.

## Verification and commit sequence

Use the repository presets from the root as each phase lands. Run the fast Debug gate and the full Release gate before publishing results. Keep full-deck, full-frequency and benchmark runs out of the fast test lane.

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug -C Debug -LE slow --output-on-failure

cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure
```

Planned CLI flow after implementation. This example uses a Windows multi-config build path.

```powershell
$holdem = './out/release/casino-holdem/Release/casino_holdem.exe'
$policy = './out/casino-holdem-policy.bin'
& $holdem --help
& $holdem solve As Ks --flop Qs Js 2d
& $holdem exact --policy-out $policy
& $holdem simulate --policy-file $policy --rounds 10000 --seed 42
& $holdem simulate --policy-file $policy --rounds 1000000 --seed 42
& $holdem simulate --policy-file $policy --rounds 10000000 --seed 42
& $holdem report --policy-file $policy --seed 42 --output-dir out/casino-holdem-report
```

Keep rules and fixtures, evaluator and settlement, exact solver, simulations, verified performance changes, exports, and finished docs in scoped commits. At each gate, record commands and results and review changes before advancing.
