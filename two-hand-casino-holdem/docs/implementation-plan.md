# Evolution 2 Hand Casino Hold’em implementation plan

**Goal.** Extend the single-hand Casino Hold’em research to two labeled hands sharing a board and dealer. Measure the value of the second hand's visible cards, compare house edge on the same stake basis, and quantify how the joint result changes bankroll risk.

**Baseline.** Model the uncapped main wagers from a fresh 52-card deck. One or both positions can receive an Ante before the cards are revealed. Each active position settles against the shared dealer. The baseline uses equal stakes on the two active positions and sufficient funds to take either action on each. [Evolution product page](https://games.evolution.com/live-casino/live-poker/2-hand-casino-holdem/) · [Evolution game rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=107)

## Phase 0 — Pin the rules and information available at the flop

1. Create `two-hand-casino-holdem/docs/rules.md`. Record the operator, version, settlement table, timing and one- vs. two-position behavior. Check which cards appear before the Play/Fold deadline when both positions have an Ante, when only one does, and whether that depends on the position. Verify that Play/Fold is separate for each active hand and that the second hand does not disappear from the decision view when the first folds. Use published table help or a documented demo to resolve visibility. Record unanswered items as modeled assumptions.
2. Reuse the standard Casino Hold’em main settlement after verifying the published two-hand paytable. Each active position folds for −1 Ante unit or adds a 2× Play wager. The dealer qualifies at a pair of fours or stronger. A played hand receives the rank-based Ante payout against a nonqualifying dealer and its Play wager pushes. Against a qualifying dealer, a win also earns even money on Play, a loss costs both wagers, and a tie pushes both. The Ante net odds are 100, 20, 10, 3 and 2 for royal flush through flush respectively, and 1 for straight or lower. [Evolution settlement table](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=110)
3. Define three information models. **One active position with the other cards hidden** provides the single-hand parity control. **One active position with the other cards visible** is conditional on the visibility audit. **Both active positions with both hands visible** is the shared-board research baseline once confirmed. Keep the active-position mask independent of the visible-card mask.
4. Record Evolution's rounded **97.84% Ante RTP** and its **93.74% Bonus RTP** disclosures. Verify the policy and information assumptions before treating the Ante disclosure as a benchmark for joint-information play. The Bonus is based on the first five available cards for each active side wager. Check settlement, allowed stakes, and published odds separately before adding an optional-wager result. [Evolution deal and Bonus rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=107) · [Evolution RTP disclosure](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=111)

**Gate.** Each scenario has an explicit ruleset and visibility ID, verified settlement fixtures and clear assumptions. Unverified visibility is published as a modeled scenario with its own label.

## Phase 1 — CMake scaffold, data model and CLI

1. Add `two-hand-casino-holdem/` to root CMake. Preserve CMake 3.22, C++20 and the existing presets. Add a `two_hand_casino_holdem_rules` library, `two_hand_casino_holdem` CLI and namespaced CTest targets guarded by `BUILD_TESTING`.
2. Reuse the existing Casino Hold’em card IDs, five-of-seven evaluator and settlement when rule parity holds. Extract the smallest shared interface needed in a scoped change. Re-run the single-hand suite and the older poker projects if shared code changes. [Single-hand implementation plan](../../casino-holdem/docs/implementation-plan.md)
3. Model eleven distinct cards with roles for hand A, hand B, dealer hole cards, three flop cards and two runout cards. Keep A and B labeled and canonicalize only within unordered roles. A decision view contains legally visible cards, active wagers and legal actions. Hidden cards remain outside the policy interface.
4. Add help and `validate-deal` with invalid card, duplicate, arity and active-position checks. Register `unit`, `smoke` and `slow` labels and resolve executable paths via CMake target expressions.

**Gate.** Debug and Release build cleanly. CTest validates the eleven-card model, information boundaries and existing game regressions.

## Phase 2 — Shared settlement, payoff moments and reference cases

1. Score the final board and dealer once per round and apply the verified main settlement to each active position. Track wager placed, net profit, per-hand outcome and the summed round result. Keep an unbet position distinct from an active Fold.
2. Cover both wins, both losses, mixed showdowns, one Fold, two Folds, a nonqualifying dealer, and ties including a board-only tie. Add tests for two-unit and unequal Ante scaling if the rules expose unequal stakes, and for invariance when the two labeled positions and their wagers are swapped.
3. Use integer arithmetic for stakes, net sums and comparisons. Bound every accumulator. A one-unit-per-position round can net from −6 to +204. The labeled full-deal second moments can exceed 64 bits. Store exact joint histograms and use a portable wider accumulator or checked conversion after weighting histogram bins. Preserve exact counts and numerators in exports.
4. Build a single-hand marginal parity test. When the second hand is hidden and the selected policy uses only its own cards and flop, integrating out the unused cards yields the same dealer/runout distribution as the single-hand game. Confirm exact numerator, payout distribution and action tie-break against the existing solver. [Single-hand exact results](../../casino-holdem/docs/exact-results.md)

**Gate.** Every settlement branch passes. The hidden-card control reproduces the one-hand wager economics on the same paytable, with an explicit combinatorial weighting check.

## Phase 3 — Conditional oracle and exact optimal policies

### Count the sample space

Use labeled A and B positions with unordered cards within each role. The turn and river order can be collapsed because both decisions precede them and settlement uses only the final board.

| Quantity | Formula | Count |
| --- | --- | ---: |
| Extra visible hand per single-hand flop state | `C(47,2)` | 1,081 |
| Visible states with both hands and flop | `C(52,2) × C(50,2) × C(48,3)` | 28,094,757,600 |
| Dealer pairs and runouts per dual-visible state | `C(45,2) × C(43,2)` | 893,970 |
| Full labeled deals | `28,094,757,600 × 893,970` | 25,115,870,451,672,000 |

Cross-check by choosing one final board, designating one of its ten flops and assigning the three disjoint labeled hole pairs. For a fixed single-hand flop state with the other two cards hidden, each dealer/runout assignment admits `C(43,2) = 903` other-hand choices. Marginalization recovers the single-hand denominator of **1,070,190** without guessing at dead cards.

### Solve and compare strategies

1. Add a brute-force `solve` oracle for fixed hole cards and flop. Enumerate disjoint dealer pairs and runouts. Return integer net sums, separate hand outcomes and a joint payoff histogram for every legal action. Include a one-visible-hand oracle that marginalizes over the second pair. Use reduced decks and full-deck fixtures with overlap checks and known hand categories.
2. With no cross-wager rule and enough balance, maximizing **expected net profit** separates by hand even though the results are correlated. For each active hand, compare the Play numerator against `−D × Ante`, with `D` the conditional completion count. Fold on exact equality. Unit-test that the two separate decisions match an explicit argmax over Fold/Fold, Fold/Play, Play/Fold and Play/Play. If available funds prevent both Play wagers, maximize over the feasible joint actions and report that as a different model.
3. Compare the existing flop-optimal single-hand policy **ignoring the other pair** with exact optimal play conditioning on **both** visible pairs. Evaluate both on identical dealt rounds and stakes. Count changed decisions, equal-EV states and expected net improvement. Show at least one verified conditional example with the same own hand and flop where changing only the second pair changes the action, if such states exist. Summarize suitedness, blocker ranks and board texture after keeping all real card IDs in the exact solver.
4. Prototype full-deck aggregation by canonical flop and final board. Score each possible pair once for the completed board. Use a dealer-score prefix with per-card occurrence counts and pair corrections to exclude the four player hole cards. Split qualifying dealer scores at both player-score thresholds, with separate tie ranges. The payoff pair is constant within each such range at a fixed board and action pair, so accumulate joint bins without iterating every disjoint dealer pair independently. Verify each range against direct enumeration.
5. Canonicalize suits jointly across A, B and flop. Use correctly weighted orbit representatives and test seat-swap symmetry on aggregates. Optimize for streaming partitions and checkpoint only if measurements show a full run warrants it. A dense table over all concrete visible states is large. Choose a compact canonical policy file, compressed shards or validated on-demand lookup from measured trade-offs. Include ruleset, visibility, version, dimensions, checksum and action tie-break.
6. Reconcile all complete counts and payoff bins to the denominator for each scenario. Run the full production enumeration for a verified global exact estimate. If the measured full run is impractical on available hardware, retain the exact conditional oracle and report a sampled estimate with its sampling method and uncertainty. For a sampled benchmark, draw representative visible states and solve each with the exact oracle. Use separate training and evaluation streams for any approximate production policy. Never estimate an action's payoff on the same sampled dealer completions that selected that action. Require global coverage before upgrading its status to exact.

**Gate.** Exhaustive reduced-deck parity uses the production counting path. Stratified full-deck fixtures cover blocker-sensitive cases, suit relabeling, shared-board ties and qualification precedence. Published figures distinguish globally exact results, conditionally exact results and simulation estimates.

## Phase 4 — Seeded Monte Carlo and equal-stake comparisons

1. Sample eleven distinct cards using a partial Fisher–Yates shuffle and unbiased bounded draws from a documented seeded RNG. Preserve one stable serial stream and document worker behavior. Score and settle the shared dealer and board once and reuse the deal across policies.
2. Compare **one hand at a two-unit Ante** with **two hands at one unit each**. Both cases stake two units initially per round. Both can require six units in total when all active positions Play. Keep a second comparison at one unit per active position and label its different exposure. Link the same-deal single-hand control to the existing one-hand policy.
3. Record per-hand and joint payoffs, both profit signs, Play frequencies, hand-rank frequencies, stake sums and outcome contributions. Report EV per original Ante staked, edge per total main-game stakes, variance of combined net, covariance and correlation. A positive or negative correlation is an output. For two nets `X` and `Y`, verify `Var(X+Y) = Var(X) + Var(Y) + 2Cov(X,Y)`. State whether win/lose refers to net profit or qualifying showdowns.
4. Use paired differences for EV improvements, ratio delta-method intervals for loss per total stake, and appropriate uncertainty for joint event rates. Run seed `42` at **10k**, **1M** and **10M** rounds. Use the 10k run as a repeatable CTest smoke with fixed integer outputs. Compare all sizes to exact benchmarks and acknowledge shared prefixes and rare-payout uncertainty.

**Gate.** Duplicate-free sampling, deterministic parity, histogram reconciliation and paired variance pass. Reports use the same total initial stake for the primary risk comparison.

## Phase 5 — Profile, optimize and prove parity

1. Benchmark the single-state oracle, a representative flop partition, the complete strategy run, artifact lookup and 1M/10M simulations. Record CPU, compiler, config, workers, seed, setup time, wall time, peak memory and throughput. Time all stages on the same machine and inputs.
2. Profile seven-card scoring, suit canonicalization, dealer-score buckets, exclusion queries, policy loading and same-deal settlement. Optimize measured hotspots with cached board scores, compact indices, suit orbit weighting or deterministic partition reduction.
3. Require outcome-bin, integer-net and action parity on exact optimized paths. Require identical aggregates for the same simulation stream. Compare any approximate bucket policy against exact conditional fixtures and report its observed regret.

**Gate.** Before/after numbers and memory costs are reproducible. The optimized path passes oracle checks and merged or restarted runs, where supported, conserve counts.

## Phase 6 — Export and generate the research report

1. Add versioned JSON, stable CSV and generated Markdown. Include ruleset and visibility IDs, chips per position, policy, seed, build revision, deal count, artifact provenance, integer counts and net/stake sums, rate denominators and intervals.
2. Generate `docs/report.md` with exact vs. simulated EV, both edge definitions, joint payoff frequencies, per-hand outcomes, correlation and same-total-stake risk. Include the mathematical separation of EV and variance. Put payoff histograms and integer checks behind reproducible CLI commands. Keep detailed exact, simulation and benchmark notes in `docs/`.
3. Test schema stability, error handling, report regeneration and cross-format agreement. Include a case where one winning hand fails to offset the other hand's loss. Report the probability of at least one hand win and the probability of a profitable round as different events.

**Gate.** A reviewer can regenerate the report and reconcile the same sample counts and results across Markdown, JSON and CSV.

## Phase 7 — Project README, docs landing page and charts

1. Add `two-hand-casino-holdem/README.md` with a centered HTML header, Shields.io badge URLs for C++20, CMake, Gambling, seeded run count and verified casino edge with its denominator. Show build and reproduction commands and link the research docs. Use a scope-specific badge for a modeled visibility assumption and label a simulated edge as an estimate.
2. Add `docs/README.md` as navigation and conclusions. Explain the gamble and the source of the edge, what extra card information changes, and why correlated payouts affect risk. Include a concrete blocker EV example from the oracle and link rules, exact results, simulation, benchmarks and the report.
3. Render PNG charts under `docs/images/` for the two-hand joint payoff grid, net-round distributions at equal total Ante, final hand frequencies and bankroll paths. In the primary bankroll figure, compare **2-unit Ante on one position** with **1 unit on each position**. Use **10,000 sessions** per scenario, **100 starting units**, at most **10,000 rounds**, no side bets and no top-ups. Stop below **six units** before the next deal and carry stopped balances forward. Show median, 10th–90th percentiles and cumulative stops. Draw from a verified joint payoff histogram or full joint deals. Never simulate the two hands by sampling their marginals independently.
4. Record chart RNG, seed, sample counts and checkpoint table. Validate local links, image alt text, badge labels, rendering and matching values across both READMEs.

**Gate.** A reader can reproduce the solver, report and charts and identify the assumptions behind every headline edge and risk number.

## Planned verification and CLI flow

Run from the repository root. Debug runs the fast lane. Release includes slow verification as registered.

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug -C Debug -LE slow --output-on-failure

cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure
```

These command shapes are the proposed Windows CLI, with artifacts under `out/`.

```powershell
$holdem = './out/release/two-hand-casino-holdem/Release/two_hand_casino_holdem.exe'
& $holdem --help
& $holdem solve --hand-a As Ks --hand-b Ad 7c --flop Qs Js 2d
& $holdem exact --policy-out out/two-hand-policy.bin
& $holdem simulate --policy-file out/two-hand-policy.bin --rounds 10000 --seed 42
& $holdem simulate --policy-file out/two-hand-policy.bin --rounds 1000000 --seed 42
& $holdem simulate --policy-file out/two-hand-policy.bin --rounds 10000000 --seed 42
& $holdem report --policy-file out/two-hand-policy.bin --seed 42 --output-dir out/two-hand-report
```

Keep rules, base model, exact solver, simulations, verified performance changes, exports and published docs in scoped commits. At each gate, record commands and results before advancing.
