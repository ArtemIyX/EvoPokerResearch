# Caribbean Stud Poker exact results

> **Research only.** Caribbean Stud Poker is a gambling game. Optimal play still has negative expected value under the modeled rules.

[Ruleset](rules.md) · [Seeded simulations](simulation-results.md) · [Implementation plan](implementation-plan.md)

The exact optimal strategy loses **0.037036782 Ante units per round** when it can see the dealer's upcard. The house edge is **3.703678181% of Ante** or **1.811524055% of all main-game stakes**. With the upcard hidden from the policy, optimal play loses **0.037956957 Ante units per round**. Seeing it reduces the Ante-based edge by **0.092017481 percentage points**.

## Strategy comparison

All policies were evaluated on the same **19,933,230,517,200** equally likely deals, with one Ante per round and a two-unit Play wager when chosen. EV is net profit per original Ante. House edge per total main stake divides the same expected loss by the average Ante plus Play stake for that policy. The 5+1 Bonus is priced separately.

| Policy | EV per Ante | House edge per Ante | House edge per total main stake | Play rate | Net sum in Ante units |
| --- | ---: | ---: | ---: | ---: | ---: |
| Optimal with upcard | −0.037036782 | 3.703678181% | 1.811524055% | 52.225476115% | −738,262,709,372 |
| Optimal without upcard | −0.037956957 | 3.795695662% | 1.853307858% | 52.403269000% | −756,604,766,060 |
| Wizard of Odds heuristic | −0.037039032 | 3.703903164% | 1.810482646% | 52.290490664% | −738,307,555,724 |
| Play pair or better | −0.039489931 | 3.948993104% | 1.976824053% | 49.882260597% | −787,161,898,460 |
| Fold every hand | −1.000000000 | 100.000000000% | 100.000000000% | 0.000000000% | −19,933,230,517,200 |

The upcard-blind policy disagrees with optimal upcard-aware play in **2,194,776** of the **122,151,120** visible states. The Wizard rule disagrees in **88,344** states and gives up **0.000002250 Ante units per round**. Its slightly higher Play rate increases average stakes and lowers its edge per total stake, even as the expected loss per round rises. [Wizard of Odds strategy](https://wizardofodds.com/games/caribbean-stud-poker/#strategy)

## Why the upcard changes the decision

Consider A♣ K♦ J♥ 8♠ 3♣. With 8♣ showing, both the player and the upcard occupy cards of rank eight, leaving fewer ways for the dealer to pair the upcard. The dealer fails to qualify in 81,459 completions. With 2♣ showing, the dealer fails to qualify in 74,684. Qualification is one part of the decision, alongside the possible wins, losses and ties.

| Information | Completions | Play EV per Ante | Fold EV per Ante | Optimal action |
| --- | ---: | ---: | ---: | --- |
| Dealer shows 8♣ | 163,185 | −0.858828936 | −1 | Play |
| Dealer shows 2♣ | 163,185 | −1.017452584 | −1 | Fold |

For each of **2,598,960** player hands, the visible policy compares the exact Play return against losing one Ante on a fold for each of the **47** possible upcards. The blind policy sums Play returns across all 47 upcards before choosing one action for that player hand. Choosing the greater conditional EV maximizes overall EV because a decision in one state has no effect on another state. Mixing the two actions averages their EVs. There were zero equal-EV decisions in either variant.

The production counter uses rank-ordered inclusion-exclusion to count qualifying wins, ties and losses and dealer nonqualification for disjoint hands. Suit symmetry reduces the work to 13 representative upcards. Each relevant suit relabeling applies to the upcard and all player cards together, preserving the totals for the two decision policies.

## Where the casino edge comes from

| Optimal with upcard | Full deals | Net contribution per original Ante |
| --- | ---: | ---: |
| Fold | 9,523,005,974,460 | −0.477745239 |
| Play and dealer fails to qualify | 4,532,514,033,720 | +0.227384820 |
| Qualifying win | 3,150,796,158,408 | +0.623682519 |
| Qualifying loss | 2,726,592,727,512 | −0.410358882 |
| Qualifying tie | 321,623,100 | 0.000000000 |
| **Total** | **19,933,230,517,200** | **−0.037036782** |

The player folds **47.77%** of rounds and loses the Ante on each. Most of that loss is recovered through Ante wins against a nonqualifying dealer and the net gain at qualifying showdowns. Together those positive contributions fall short of the folding loss. Exact main-game RTP rounds to Evolution's published **96.30% per Ante** and **98.19% per total main stake**. [Evolution RTP disclosure](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=134)

## 5+1 Bonus

Across **20,358,520** equally likely six-card sets, the Bonus returns **−1,742,976** units of net profit for one Bonus unit per set. Its **8.561408197%** house edge is independent of the Play/Fold strategy. Progressive Jackpot EV depends on the meter and sharing rules and is outside this calculation.

## Reproduce

From the repository root, build Release and run the CLI. This example uses the Windows multi-config output path.

```powershell
cmake --preset release
cmake --build --preset release
$stud = './out/release/caribbean-stud-poker/Release/caribbean_stud_poker.exe'
& $stud exact
& $stud solve 12 24 35 45 1 6
& $stud solve 12 24 35 45 1 0
ctest --preset release -C Release --output-on-failure
```
