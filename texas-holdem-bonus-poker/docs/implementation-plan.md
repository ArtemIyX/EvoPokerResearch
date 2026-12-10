# Texas Hold’em Bonus Poker implementation plan

Texas Hold’em Bonus Poker is the next Evolution game for the repository. It shares a seven-card hand evaluator with Ultimate Texas Hold’em, and its two optional one-unit bets make it possible to measure how much the flop and turn decisions each add to expected value.

## Phase 1 — Rules and CMake scaffold

1. Add the `texas-holdem-bonus-poker/` C++20 project to the root CMake build. Give its library, CLI, and CTest targets distinct names. Follow the existing convention for standalone builds and presets. Add `docs/rules.md` before implementing settlement.
2. Model one player against the dealer with a fresh 52-card deck, two hole cards each, and a common five-card board. Post a one-unit Ante. Before seeing the board, fold for −1 unit or post a two-unit wager. At the flop and turn, independently check or add one unit. Settle after the river. Write a terminology table mapping the operator’s Flop, Turn, and River **bet names** to decisions taken preflop, on the flop, and on the turn. [Evolution deal and betting rules](https://cdpdf.hollywoodbets.net/GAMERULES/EvolutionGameRules30122024.pdf#page=152)
3. Confirm the payout cases against the rulebook. A player win pays each Play wager even money, and pays Ante even money with a straight or better. The Ante pushes on other wins. A dealer win takes all posted wagers. A showdown tie pushes all posted wagers. Use standard best five of seven for both hands. Keep the optional starting-hand Bonus and progressive jackpot outside the main-game EV and isolate them for later research. [Evolution settlement table](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=117)
4. Record the published reference of 97.96% RTP per Ante and 99.47% RTP per total wagered. Compare only after matching the paytable and denominator. Acceptance gate includes root configuration, a Release build, CTest discovery, and the CLI help smoke run. [Evolution published RTP](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=118)

## Phase 2 — Evaluation, settlement, and reference enumeration

1. Reuse the Ultimate Texas Hold’em card representation and evaluator where practical. Validate the seven-card evaluator against a reference that checks all 21 five-card subsets. Cover ace-low straights, double trips, flush kickers, the board playing and ties.
2. Represent net profit in signed integer units. Let `g` be +1 for a player showdown win, 0 for a tie, and −1 for a loss. Let `a` be +1 for a player win with straight or better, −1 for a dealer win, and 0 otherwise. A continuing hand nets `a + (2 + flop_bet + turn_bet) * g`. A fold nets −1. Track amount posted separately, including Ante on folds and every wager on refunded outcomes.
3. Build a simple enumerator over completions conditioned on visible cards. A flop is an unordered set of three cards. Turn and river occupy distinct roles. Dealer cards and player cards each form an unordered pair. Reject duplicate cards and validate the conservation of each card role and each outcome count.
4. Add CTest fixtures for fold, a winning pair with Ante refunded, a winning straight with Ante paid, a dealer win, a tie, and all four optional wager combinations. Include case(s) where a flop check is followed by a turn bet. Verify that every settlement component sums to the reported net profit.

## Phase 3 — Turn, flop, and preflop exact solvers

1. **Turn.** For a fixed player hand and four visible board cards, enumerate all 45,540 completions (46 rivers × 990 dealer pairs per river). Bet one unit when wins exceed losses and check otherwise. Sum the conditional increment as `max(0, wins - losses)`. Compare selected exact results with the reference enumerator, including positive, negative and tied bet EV.
2. **Flop.** Enumerate 47 turn cards with 45,540 completions each, giving 2,140,380 completions per player/flop state. The flop bet depends on the showdown win/loss count over this entire set. Add `max(0, flop_wins - flop_losses)` once per flop state and sum the optimal turn increments over the 47 children. Check that the flop and turn increments are maximized using only the cards visible at each decision. Both checks and bets leave the full menu of later actions available.
3. **Preflop.** For a given hole pair, sum the base continuation payoff and optional increments across `C(50, 3) = 19,600` possible flops. Compare the resulting integer numerator with the fold numerator, `−41,951,448,000`. Fold on equality. Emit Continue/Fold, continuation EV, fold EV, and decision margin for each of the 169 starting-hand classes. Validate multiplicities of 6 for pairs, 4 for suited nonpairs and 12 for offsuit nonpairs, totaling 1,326 hole combinations.
4. **Forced checks.** Solve four policies with the same rules and deal distribution. Optimize both streets, force a flop check only, force a turn check only, or force both. Recompute the preflop choice for each policy. Also compare the restrictions with the unrestricted preflop decisions held fixed to isolate the value of the two optional bets. Report EV deltas, changes in preflop decisions, and wager volume. Test the EV ordering implied by policy inclusion on exhaustively enumerated deal sets with the same starting-state weights.
5. **Whole-game enumeration.** Weight representative states by exact suit multiplicities. Accumulate realized outcomes, stakes, hand categories, and the histogram of integer net payoffs, preserving the joint correlation between street actions and payouts. Verify 55,627,620,048,000 labeled deals at full coverage. Test suit permutations, flop ordering, turn/river roles, no use of hidden cards at each action, and parity with direct enumeration on selected states. If full coverage is still running, record missing coverage and withhold the exact whole-game edge until the run finishes.

## Phase 4 — Seeded Monte Carlo and validation

1. Deal nine cards per round from a fresh logical deck using a partial Fisher–Yates shuffle. Evaluate actions in street order. Use the same dealt rounds for all four policies, reserve seed 42 for baseline runs, and record the RNG, bounded sampling method, policy version, and worker configuration. Label any approximation used to supply policy decisions and quantify its disagreement with the exact policy before comparing estimates.
2. Add a 10,000-round CTest smoke fixture with deterministic counts under the declared baseline configuration. Verify exact round conservation, legal dealing, net-profit and stake reconciliation, same-seed reproducibility, and paired policy differences. Keep 1M- and 10M-round runs outside default CTest.
3. Run 10,000, 1,000,000 and 10,000,000 rounds in Release mode with the same baseline configuration. Export raw counts, EV in Ante units, edge per Ante, edge per total wagered, and 95% confidence intervals. Use per-round net profit for the EV interval, the joint profit/stake variation for the total-wager ratio interval, and per-deal differences for paired policy intervals. Compare each estimate with the exact result for the same policy and disclose any large deviations. Keep smoke-test assertions deterministic.

## Phase 5 — Profiling and exact-run completion

1. Measure Release wall time, throughput, and peak memory for identical turn, flop, and preflop jobs and the 10M simulation. Record hardware, compiler, flags, and worker count. Profile evaluator work, state aggregation, policy lookups, random dealing, and export.
2. Apply measured improvements. Candidate changes include canonicalizing suits jointly across the hole cards and visible board, streaming exact aggregates per canonical flop, and reusing complete-board evaluations across flop/turn partitions when profitable. Preserve information boundaries when merging states. Verify orbit weights against direct counts before using them in whole-game totals.
3. Require exact integer count and numerator parity for identical workloads. Require simulation parity for a preserved seeded deal stream. Rebuild and run CTest, then run the full exact job and regenerate the matched simulations with the verified policy. Publish reproducible before/after timings and final coverage.

## Phase 6 — Export and Markdown report

1. Export exact and simulated results to versioned JSON and CSV. Include ruleset, policy, seed, coverage, rounds or weighted deal counts, outcome and wager counts, net-payoff histogram, EV numerator, stake denominator, and uncertainty where applicable. Round only for display.
2. Generate `docs/report.md` from the exports. Show exact versus simulated action rates, net-positive/zero/negative round rates, fold rate, showdown win/tie/loss rates, and best-five frequencies. Label the denominator for each distribution and distinguish all dealt hands, including the hypothetical completion of folds, from hands that reached showdown.
3. Report `EV = net_profit / deals`, `Ante edge = -EV`, and `total-wager edge = -net_profit / amount_posted` as rates, displayed as percentages for the edges. Include the 169-class data, the unconditional per-round EV contribution of each wager, policy deltas, coverage and published reference values. Use CTest fixtures for export schema, arithmetic, and report regeneration.

## Phase 7 — README, conclusions, and plots

1. Add the project `README.md` and `docs/README.md`, cross-linked with the rules, implementation plan, report, and reproduction commands. Follow the previous project’s centered HTML header and Shields.io badges, including Gambling and the verified Ante-denominated Casino Edge.
2. Generate reproducible plots from verified data. Show the 13×13 starting-hand matrix with action and EV margin, a labeled hand-frequency distribution, and a forced-check policy comparison. Explain preflop selection, the value of the two later decisions, and how the conditional Ante payout affects average profit. State that this is a gambling game analyzed for research and that individual outcomes vary.
3. Generate a seeded finite-bankroll example with 10,000 sessions, each starting at 100 units over at most 10,000 rounds. Reserve five units at the start of each round to cover Ante and all legal bets. Stop a session when its balance drops below five and carry its terminal balance forward in cohort summaries. Sample the verified policy’s unconditional per-round payoff distribution. Plot sample paths, median and percentile bands, and cumulative share stopped. Record the seed, round cap, stake rule, and data source beside the chart.
4. Verify chart values against the exports, check relative links, and follow the reproduction commands from a clean build. Finish with CTest and archive the 10k, 1M and 10M comparisons with the exact results.

## Verification commands

Run from the repository root. Add the proposed target and CTest label during Phase 1. The later exact and simulation CLI invocations belong in the README once their flags and artifact paths are implemented.

```powershell
cmake -S . -B build
cmake --build build --config Release --target thbp_cli thbp_tests
ctest --test-dir build -C Release -L thbp --output-on-failure
```
