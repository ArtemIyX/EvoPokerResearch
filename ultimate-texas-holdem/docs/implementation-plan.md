# Evolution Ultimate Texas Hold’em implementation plan

**Research question.** How much EV does it cost to delay the Play bet, and how much house edge remains under the best legal strategy? Compare optimal play, forced waiting, and a reproducible simplified strategy. Use the existing C++20 and CMake project structure. Treat the results as gambling research.

**Baseline.** Fresh 52-card deck, one player, one dealer, no extra visible cards, uncapped payouts, one Ante unit and an equal mandatory Blind. Main-game analysis comes first. Analyze optional Trips independently against a named paytable. [Evolution product description](https://games.evolution.com/live-casino/live-poker/ultimate-texas-holdem/) · [Evolution rules v2.7.4](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=118)

## Phase 0 — Pin the rules and measures

1. Write `docs/rules.md`. Record the operator document and version, table assumptions, deal sequence, wager sizes, and best-five-of-seven hand evaluation. Document legal actions explicitly. Preflop offers Check, Play 3× or Play 4×. Flop offers Check or Play 2×. The final decision sees both remaining community cards and offers Fold or Play 1×. A Play wager commits the hand through showdown.
2. Transcribe the Ante, Blind and Play settlements as net profit and record the original amount wagered separately. Qualification is pair or higher and changes only Ante settlement. A nonqualifying dealer can still win the Play and Blind. Ties push all main wagers, including high-card ties. Fold loses Ante and Blind.
3. On a winning showdown, the Blind pays 500 for a royal flush, 50 for another straight flush, 10 for quads, 3 for a full house, 1.5 for a flush, 1 for a straight, and pushes below a straight. Use signed integer half-Ante units internally. Fold is −4 internally, and a maximum-raise qualifying loss is −12.
4. Report EV per round in Ante units, edge per Ante, edge per initial Ante-plus-Blind, and edge per total main money wagered. Define the last as loss divided by aggregate Ante, Blind and Play stakes, including ties and pushes. The published baseline is about 2.185% per Ante and 0.526% per total stake. The Evolution document calls 97.82% the initial main bet RTP. Record its wording and reconcile the denominator against the published mathematical benchmark before comparing it to the two-unit opening stake. [Evolution settlement and paytables](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=121) · [Published exact analysis](https://wizardofodds.com/games/ultimate-texas-hold-em/)
5. Pin the separate Trips paytable and its settlement after Fold. Its result depends on the player's final best five cards. Check whether the operator uses the 50/40/30/8/7/4/3 table before publishing its edge. [Evolution Trips rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=122)

**Gate.** Every decision and settlement fixture has a known payout, stake and denominator. Resolve any conflicting descriptions against the detailed table help.

## Phase 1 — Scaffold and settlement

1. Add `ultimate-texas-holdem/` to root CMake. Preserve CMake 3.22, C++20, Debug/Release presets and previous games. Add `ultimate_texas_holdem_rules`, CLI `ultimate_texas_holdem`, and CTest targets guarded by `BUILD_TESTING`.
2. Reuse existing Casino Hold’em card IDs, deck sampling primitives and seven-card evaluator where the interfaces fit. Keep Ultimate-specific rules in the new module. Build a simple best-of-21 five-card scoring reference for evaluator parity if one is unavailable.
3. Model a full nine-card deal and distinct preflop, flop and river decision views. Validate duplicate cards, role sizes, legal stage transitions and the one-Play constraint. Policy entry points receive only visible cards and legal actions. Test that changing hidden cards leaves an action selected from the same visible state unchanged.
4. Implement a deterministic settlement API returning the net contribution and amount staked for each wager. Table-drive CTest fixtures for qualifying and nonqualifying wins/losses/ties, all Play sizes, every Blind multiplier, Fold, board-only best hands, kickers, wheel straights and royal payouts. Settle Trips separately, including a winning Trips wager after Fold.
5. Add CLI help, deal validation, and an explicit settlement command. Test exit status for malformed options, duplicate cards, wrong arity, and illegal actions.

**Gate.** New and existing game suites pass. Two scores, three main wagers and an optional side wager reconcile to round net and stakes.

## Phase 2 — Exact river reference

1. For fixed player cards and final board, score the player once. Enumerate `C(45,2) = 990` legal dealer pairs and settle Play 1× for each. Compare the signed sum against Fold's constant `−4 × 990` in half-Ante units. Expose both action EVs, their gap, chosen action, and outcome and payoff counts in `solve --street river`.
2. Use a deterministic tie-break. Prefer the smaller immediate Play stake on equal EV, giving Fold over Play on the river, Check over Play on earlier streets, and Play 3× over Play 4× when both are tied and preferred to Check. Track exact ties separately so the reports can explain strategy matches with different total stake.
3. Also tally the numerators for all fixed Play sizes at that board. With a fixed showdown, net is the sum of an Ante-plus-Blind contribution and the signed Play multiplier. Store integer counts to recover each multiplier's EV and exact payoff distribution.
4. Test reduced decks with exhaustive independent counts, full-deck fixtures with all 990 assignments, suit permutations, card reordering within roles, and Fold/Play comparisons on both sides of the threshold. Include a shared-board tie and a nonqualifying dealer that still wins.

**Gate.** Exact hand counts, wager net, action selection and tie-break match direct reference settlement for every fixture.

## Phase 3 — Backward induction and global exact EV

1. **Flop.** For fixed player cards and flop, enumerate the 1,081 unordered turn/river pairs. Play 2× averages the committed settlement. Check averages the optimal river action value over those runouts. Choose the better value after averaging. Keep each runout's river choice available to distinguish a final Fold from a showdown in the exact histogram.
2. **Preflop.** For each concrete starting hand, average over the 19,600 flops. Compare Play 3× and Play 4× committed settlement over all completions with Check's mean optimal flop value. Derive and test that the difference between Play 4× and Play 3× is one signed showdown unit averaged over completions. Preserve both legal actions and report how often 3× is uniquely optimal, ties, or is dominated at each starting hand.
3. **Prove information ordering.** A maximum is taken only after conditioning on cards visible at that street. Include a reduced-deck test where picking the best action with hidden dealer cards available would inflate EV. Check that removing an action or forcing a wait cannot raise optimal EV under the same rules.
4. **Canonicalize safely.** Preflop has 169 exact suit-symmetry classes with weights 6 for pairs, 4 for suited, 12 for offsuit, summing to 1,326. A flop key needs jointly canonicalized hole and flop suits. A final-board cache can omit the flop partition, but an action or policy replay key must preserve the flop role. Test suit-orbit sizes and cache hits against exhaustive concrete reduced-deck results.
5. **Account for every deal.** Cross-check the selected policy's distribution using both deal orderings below. Score a completed board once per hole assignment where reuse is available. If aggregating by final boards, distribute to all ten possible three-card flop histories with the correct weights. Accumulate strategy-conditioned stake and payoff cells, including zero and Fold.
6. **Build the exact artifact.** Partition work by canonical starting hand and then by canonical flop if needed. Store versioned strategy data with ruleset, action encoding, tie-break, weights, coverage, checksum, revision and resume metadata. Write partitions atomically, reject corrupt/incompatible data, and merge integer aggregates deterministically across worker counts. Bound accumulators for weighted moments, use a sufficiently wide representation, and keep integer counts and net numerators exact.
7. **Compare policies.** Produce exact EV, stakes and outcome distributions for the optimal policy, forced wait until flop, and forced wait until river. For an optional simplified policy, pin its source/version and replay it over the same outcomes. Export starting-hand action EVs and gaps, plus sample exact flop and river action flips.
8. **Run production.** Start with one paired, suited and offsuit class, then schedule all 169 after measuring cost. If the measured full run is impractical, publish completed partitions and conditional exact results with explicit coverage. Use a fixed independently evaluated policy for any global Monte Carlo estimate, and publish its approximation/regret where measured. Full weighted coverage is required for an exact global optimality claim.

| Count | Formula | Expected count |
| --- | --- | ---: |
| Dealer pairs per river | C(45,2) | 990 |
| Runouts per flop | C(47,2) | 1,081 |
| Completions per flop | C(47,2) × C(45,2) | 1,070,190 |
| Flops per starting hand | C(50,3) | 19,600 |
| Full labeled deals with flop history | C(52,2) × C(50,3) × C(47,2) × C(45,2) | 27,813,810,024,000 |
| Independent deal-order check | C(52,5) × 10 × C(47,2) × C(45,2) | 27,813,810,024,000 |

**Gate.** Direct and optimized paths agree on counts, values and actions. Full output matches the applicable reference within rounding or explains each difference, including tied-action stake differences. Exact optimal EV dominates all constrained-policy EVs.

## Phase 4 — Seeded Monte Carlo and CTest

1. Draw nine distinct cards using a documented seeded RNG and unbiased bounded sampling. Preserve a deterministic serial reference. Evaluate all policies on the same deals and keep policy-building seeds separate from evaluation seeds if an approximation is used.
2. Track per-street Check, Play and Fold counts, showdown wins/losses/ties, profitable and losing rounds, rank frequencies, Ante/Blind/Play net contributions and stakes. Show category rates across all scheduled deals, including folds, and label showdown-only rates separately.
3. Report EV, house edge under all three stake denominators, standard error, 95% confidence intervals, and paired policy EV deltas. Use ratio uncertainty for EV per variable total stake, event intervals for frequencies, and explicit counts for rare payouts. Compare against exact results and explain sampling deviations using the observed uncertainty.
4. Run seed `42` at **10,000**, **1,000,000**, and **10,000,000** rounds. Use the 10k run as a CTest smoke with fixed integer outputs. Compare prefix determinism and JSON/CSV parity. The three runs share prefixes, so their estimates are dependent.
5. Add CTest labels `unit`, `smoke`, and `slow`. Use a fixture for policy artifact generation and a reduced fixture for end-to-end testing if the production artifact is too large to build in CTest. Register validation for missing, corrupt and wrong-ruleset artifacts. Keep full 1M and 10M experiments as explicit Release commands.

**Gate.** All CTests pass. Every simulation count and stake reconciles, and all three runs have recorded seed, policy provenance, EV, intervals, and comparison to the exact coverage available.

## Phase 5 — Profile and optimize

1. Profile dealer scoring, completed-board reuse, suit canonicalization, partition I/O, policy lookup and simulation throughput. Record compiler, CPU, workers, seed, setup time, wall time, peak memory and work performed.
2. Benchmark direct and optimized river/flop paths, at least one full preflop class, policy loading, and the 1M and 10M runs. Try board-level rank buckets and per-card dealer exclusions only where measured cost warrants them. Keep the direct oracle for regression testing.
3. Require identical weighted counts, integer net/stake sums, action tables and same-stream simulations. Record before/after numbers and any regression or inconclusive result. Rerun Debug fast and full Release suites.

**Gate.** Published speedups have matching inputs and parity. Full-solve coverage and reproducible estimates remain visible even if a faster path is still needed.

## Phase 6 — Export and report

1. Add stable versioned JSON, CSV and generated Markdown. Include rule and paytable identifiers, revision, seed, solver coverage, artifact checksum, exact integer numerators and denominators, stakes, CI method, policy restrictions and action tie-break.
2. Generate `docs/report.md` with exact versus 10k/1M/10M results, house edge on each denominator, action frequencies, player hand frequencies, winning-round rate and relative EV of forced waiting. Include a wager contribution breakdown so the explanation of house edge follows the actual payoffs.
3. Verify report regeneration and cross-format equality down to integer totals. Add a table of exact `AKs`, `AKo`, a pocket pair, and at least one near-boundary hand with action EVs.

**Gate.** Reproduction commands regenerate the table and support every headline number with a traceable file or denominator.

## Phase 7 — README, conclusions and charts

1. Add project `README.md` with centered HTML header, Shields.io badges, Windows build/reproduction commands, and links to docs. Label the scope and denominator of any casino edge badge. Give the main result and a gambling research notice.
2. Add `docs/README.md` as a conclusions and navigation page. Link rules, this plan, exact results, simulation methodology, benchmark notes and the generated report. Explain why checking sometimes beats a larger immediate raise and why qualified/unqualified outcomes and payout asymmetries still give the house edge.
3. Render data-derived PNG charts under `docs/images/`. Publish the 13×13 preflop strategy and EV-gap matrix, street action frequencies, final hand frequencies, and net payoff distribution. Show one exact flop and one river decision where the board changes continuation value.
4. Simulate 10,000 sessions per selected policy from 100 units over up to 10,000 rounds. Use one-unit Ante, one-unit Blind and a reserved 4× Play capacity. Stop before opening a round below six units and carry stopped balances forward. Sample the full net-round histogram with documented seed and source, then chart median, 10th–90th percentiles and cumulative stop rates. Report the bankroll rule and checkpoint counts.
5. Check every local link and chart, image alt text, badge labels, and headline values. Keep tracked report assets reasonably sized and put large regenerated tables and simulation exports under `out/`.

**Gate.** Readers can reproduce the results and see which findings are exact, estimated or dependent on the operator's paytable.

## Verification and command sequence

Run from the repository root. These CLI shapes are planned interfaces.

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug -C Debug -LE slow --output-on-failure
cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure

$uth = './out/release/ultimate-texas-holdem/Release/ultimate_texas_holdem.exe'
& $uth solve --street river --hole As Ks --board Qs Js 2d 3h Tc
& $uth solve --street flop --hole As Ks --board Qs Js 2d
& $uth exact --output-dir out/uth-exact --workers 16
& $uth simulate --policy-dir out/uth-exact --rounds 10000 --seed 42 --output-dir out/uth-runs
& $uth simulate --policy-dir out/uth-exact --rounds 1000000 --seed 42 --output-dir out/uth-runs
& $uth simulate --policy-dir out/uth-exact --rounds 10000000 --seed 42 --output-dir out/uth-runs
& $uth report --exact-dir out/uth-exact --simulation-dir out/uth-runs --output-dir out/uth-report
```

Keep rules, base model, reference oracle, global strategy, simulations, optimizations, and published docs in scoped commits. The first implementation milestone is **Phase 0 through the exact river oracle**, with CTest and a reproducible river example.
