# Ultimate Texas Hold’em seeded simulation

[Research report](report.md) · [Exact results](exact-results.md) · [Rules](rules.md) · [Performance benchmarks](performance-benchmarks.md) · [Implementation plan](implementation-plan.md)

At **10 million rounds**, optimal play lost **0.022489850 Ante units per round**, an estimated casino edge of **2.248985% per Ante** versus **2.184971% exact**. The simulation’s 95% interval was **1.944922%–2.553048% per Ante**. The same run estimated **0.541589%** edge per total stake versus **0.526219% exact**.

## Seed 42 results

The exact reference covers **27,813,810,024,000** weighted deal histories. The simulations replay its optimal policy and both forced-wait policies on the same deals. All nine simulated EV intervals contain their corresponding exact EV.

| Rounds | Strategy | EV per Ante | EV 95% interval | Edge / Ante | Edge / opening stake | Edge / total stake |
| ---: | --- | ---: | --- | ---: | ---: | ---: |
| 10,000 | Optimal | +0.051200 | [−0.075429, +0.177829] | −5.120000% | −2.560000% | −1.237103% |
| 10,000 | Wait until flop | −0.095800 | [−0.210645, +0.019045] | 9.580000% | 4.790000% | 2.957886% |
| 10,000 | Wait until river | −0.264200 | [−0.374483, −0.153917] | 26.420000% | 13.210000% | 9.463768% |
| 1,000,000 | Optimal | −0.023971 | [−0.033509, −0.014433] | 2.397100% | 1.198550% | 0.577665% |
| 1,000,000 | Wait until flop | −0.157478 | [−0.165390, −0.149566] | 15.747800% | 7.873900% | 4.860725% |
| 1,000,000 | Wait until river | −0.322588 | [−0.329828, −0.315348] | 32.258800% | 16.129400% | 11.575807% |
| 10,000,000 | Optimal | −0.022490 | [−0.025530, −0.019449] | 2.248985% | 1.124493% | 0.541589% |
| 10,000,000 | Wait until flop | −0.155782 | [−0.158312, −0.153252] | 15.578215% | 7.789108% | 4.806561% |
| 10,000,000 | Wait until river | −0.321013 | [−0.323332, −0.318693] | 32.101265% | 16.050633% | 11.518044% |

The 10k optimal run won **512 Ante units**. Its interval spans a loss and a gain. The scheduled player hands included 1 royal flush at 10k, 31 at 1M, and 309 at 10M. Rare high payouts contribute to the spread of round results.

At 10M, using the same cards for each policy gives tighter intervals on the value of the added decisions.

| Comparison | Paired EV gain per Ante | 95% interval | Exact gain |
| --- | ---: | --- | ---: |
| Optimal over waiting until flop | 0.133292300 | [0.132354596, 0.134230004] | 0.133118712 |
| Optimal over waiting until river | 0.298522800 | [0.297345032, 0.299700568] | 0.298484132 |
| Wait until flop over waiting until river | 0.165230500 | [0.164822698, 0.165638302] | 0.165365420 |

## Sampling and uncertainty

The sampler uses `std::mt19937_64` and partial Fisher–Yates with rejection before reducing to a bounded integer. It draws nine distinct cards per round. Deal generation follows one serial sequence. Workers evaluate fixed slices and merge integer totals, so changing worker count preserves the deals and results. The 10k, 1M and 10M runs use nested prefixes of seed 42, so the three estimates are dependent.

Preflop and flop actions come from verified exact checkpoints. River decisions use exact dealer-pair counting, stopping early when the bounds on the remaining pairs settle the choice. The actual dealer hand becomes an input only at settlement.

EV intervals use the sample variance of net per round. Paired intervals use the variance of on-deal policy differences. Ante and opening-stake edges rescale the EV interval. Total-stake edge divides aggregate loss by aggregate wager amount, including pushes, with a ratio delta-method interval. The exports report Wilson intervals for event rates, and separate scheduled final hand ranks from showdown ranks.

## Reproduce

Run from the repository root in PowerShell.

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure

$uth = './out/release/ultimate-texas-holdem/Release/ultimate_texas_holdem.exe'
$policy = "out/uth-policy-$(git rev-parse --short HEAD)"
& $uth exact --output-dir $policy --workers 16
& $uth simulate --policy-dir $policy --rounds 10000 --seed 42 --workers 1 --output-dir out/uth-phase4-runs
& $uth simulate --policy-dir $policy --rounds 1000000 --seed 42 --workers 16 --output-dir out/uth-phase4-runs
& $uth simulate --policy-dir $policy --rounds 10000000 --seed 42 --workers 16 --output-dir out/uth-phase4-runs
```

Each JSON/CSV pair includes the deal count, seed, workers, ruleset, build revision, exact policy fingerprint, stake and payoff totals in half-Ante units, and intervals. Exported edge values are fractions, converted to percentages above. CTest pins the seed-42 10k net and stake integers for all policies, checks invalid artifacts, compares bounded river choices against the direct oracle, and checks serial/parallel results across a batch boundary.

## Generate the Markdown report

After the exact and simulation commands above, enumerate the unconditional seven-card hand frequencies and render the validated exports. The generator uses Python 3 and its standard library.

```powershell
& $uth frequencies --output-dir $policy
python -B ultimate-texas-holdem/tools/generate_report.py --exact-dir $policy --simulation-dir out/uth-phase4-runs --output ultimate-texas-holdem/docs/report.md
```

Append `--check` to validate the existing report against the same inputs. A fresh build records its own revision and checkpoint digest. The published report was generated from `out/uth-phase6/exact` and `out/uth-phase6/runs`; those directories reproduce its original provenance.
