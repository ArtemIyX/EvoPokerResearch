# Caribbean Stud Poker seeded simulations

> **Research only.** Caribbean Stud Poker is a gambling game. The exact return remains negative under optimal play.

[Exact results](exact-results.md) · [Ruleset](rules.md) · [Implementation plan](implementation-plan.md)

The 10-million-round run estimated a **3.623140%** house edge per Ante with the dealer upcard, compared with the exact **3.703678%**. The simulation also estimated the value of the upcard at about **0.0009123 Ante units per round**, close to the exact **0.000920175**.

## Main game

All runs use seed `42`, a one-unit Ante, and a two-unit Play wager when the policy plays. The simulator samples ten distinct cards from a fresh deck with a partial Fisher–Yates shuffle, driven by one serial `std::mt19937_64` stream with rejection sampling for bounded draws. Each run starts from the same seed, so the shorter runs are prefixes of the longer runs. All policies see the same sampled deals. The two optimal policies load the versioned, checksummed action table produced by exact enumeration.

| Rounds | Optimal policy | Player EV per Ante | EV 95% CI | Edge per Ante | Edge per total main stake | EV difference from exact in SEs |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| Exact | With upcard | −0.037036782 | — | 3.703678% | 1.811524% | — |
| Exact | Without upcard | −0.037956957 | — | 3.795696% | 1.853308% | — |
| 10,000 | With upcard | −0.028800000 | [−0.074787, 0.017187] | 2.880000% | 1.405152% | 0.35 |
| 10,000 | Without upcard | −0.026000000 | [−0.072001, 0.020001] | 2.600000% | 1.265823% | 0.51 |
| 1,000,000 | With upcard | −0.034454000 | [−0.039043, −0.029865] | 3.445400% | 1.684300% | 1.10 |
| 1,000,000 | Without upcard | −0.035160000 | [−0.039752, −0.030568] | 3.516000% | 1.716090% | 1.19 |
| 10,000,000 | With upcard | −0.036231400 | [−0.037693, −0.034770] | 3.623140% | 1.772042% | 1.08 |
| 10,000,000 | Without upcard | −0.037143700 | [−0.038607, −0.035681] | 3.714370% | 1.813451% | 1.09 |

The EV intervals contain both exact optimal values at every run size. The total-stake intervals also contain their exact values. At 10M, these intervals are **[1.700350%, 1.843734%]** with the upcard and **[1.741817%, 1.885085%]** without it. The edge per Ante is the negative of EV expressed as a percentage. The edge per total main stake divides the loss by the total Ante plus Play stakes. Its interval uses the ratio delta method, including the same-round covariance between net profit and stake.

At 10M, the Wizard of Odds heuristic estimates **3.622990%** edge per Ante against **3.703903%** exact. The pair-or-better policy estimates **3.874080%** against **3.948993%** exact. Fold-all loses exactly one Ante per round on every run.

## Value of the dealer upcard

The paired estimate subtracts the upcard-blind net from the upcard-aware net on each sampled deal. This removes noise from deals where the strategies settle identically.

| Rounds | Upcard EV gain per Ante | Paired 95% CI |
| ---: | ---: | ---: |
| Exact | +0.000920175 | — |
| 10,000 | −0.002800000 | [−0.008146055, 0.002546055] |
| 1,000,000 | 0.000706000 | [0.000162833, 0.001249167] |
| 10,000,000 | 0.000912300 | [0.000740146, 0.001084454] |

The 10k run estimated a negative gain, and its interval spans zero. Both larger-run intervals contain the exact gain and sit above zero. The 10M paired interval for the gain over the Wizard heuristic is **[−0.000036331, +0.000033331]** Ante units per round. It contains the much smaller exact advantage of **+0.000002250**.

## 5+1 Bonus

The Bonus uses one separate unit per round. Its return is independent of Play/Fold. Bonus results are excluded from the main-game stakes and EV above.

| Rounds | Player EV per Bonus unit | EV 95% CI | House edge | Bonus royal flushes |
| ---: | ---: | ---: | ---: | ---: |
| Exact | −0.085614082 | — | 8.561408% | 188 of 20,358,520 sets |
| 10,000 | 0.032300000 | [−0.077697, 0.142297] | −3.230000% | 0 |
| 1,000,000 | −0.087029000 | [−0.097618, −0.076440] | 8.702900% | 9 |
| 10,000,000 | −0.085347800 | [−0.088714, −0.081981] | 8.534780% | 92 |

The 10k Bonus estimate is **2.10 standard errors** above exact EV, which falls outside its interval. The 1M and 10M intervals contain the exact value. The Bonus payoff distribution is skewed by rare large prizes, so normal intervals are approximate. At 10M, **92** Bonus royal flushes were sampled versus about **92.35** expected from the exact hit rate. Those hits alone contributed **+0.0092** units to average Bonus EV per round.

## Reproduce

From the repository root, build Release and generate the policy file once. This example uses the Windows multi-config output path.

```powershell
cmake --preset release
cmake --build --preset release
$stud = './out/release/caribbean-stud-poker/Release/caribbean_stud_poker.exe'
$policy = './out/caribbean-policy.bin'
& $stud exact --policy-out $policy
& $stud simulate --policy-file $policy --rounds 10000 --seed 42
& $stud simulate --policy-file $policy --rounds 1000000 --seed 42
& $stud simulate --policy-file $policy --rounds 10000000 --seed 42
ctest --preset release -C Release --output-on-failure
```

The `caribbean_stud_poker.cli_simulation` test uses a freshly generated policy table and verifies the 10k integer totals and reproducibility. The CLI also prints outcome counts, profit signs, hand and Bonus category counts, and uncertainty estimates for all five policies.
