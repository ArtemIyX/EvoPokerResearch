# Casino Hold’em exact results

[Rules](rules.md) · [Research conclusions](README.md) · [Full report](report.md) · [Seeded simulations](simulation-results.md)

The exact optimal flop strategy loses **0.021576458 Ante units per round**, or **2.157645836% of Ante** and **0.817348413% of total main stakes**. Hiding the flop from the policy increases expected loss to **0.078813598 units per Ante**. The flop information is worth **0.057237139 Ante units per round** under these modeled rules.

| Policy | EV per Ante | Edge per Ante | Edge per total stake | Play rate |
| --- | ---: | ---: | ---: | ---: |
| Optimal with flop | −0.021576458 | 2.157646% | 0.817348% | 81.990581% |
| Optimal hole only | −0.078813598 | 7.881360% | 2.643066% | 99.095023% |
| Made hand or draw | −0.126216840 | 12.621684% | 5.585396% | 62.988272% |
| Always Play | −0.078996432 | 7.899643% | 2.633214% | 100% |
| Always Fold | −1.000000000 | 100% | 100% | 0% |

The heuristic plays any pair or higher, four cards of one suit, or four distinct ranks in a valid straight window among the five visible cards. It disagrees with optimal play on **7,233,888 visible states**. Its high fold rate forfeits too many Antes despite betting less in total.

## Proof and parity

The production solver reduces the 22,100 concrete flops to **1,755 flop suit classes**. For each canonical flop and final board, score every legal hole pair once. Inclusion-exclusion removes dealer pairs sharing either player card. Aggregate the two hidden-card groups into **1,070,190** equally likely completions per visible state and expand the suit orbits. This reconstructs all **25,989,600** decision states and **27,813,810,024,000** labeled deals. The hole-only comparison aggregates all flops for each globally suit-equivalent starting hand class before choosing.

Fold always returns −1 per Ante. Compare that to average Play profit for each state and choose its larger value. A randomized choice can only average those two payoffs. Fold on exact equality. The **36** tied states add **38,526,840** folded deals relative to the published return table, with no change to total profit.

The result exactly matches the independent **−600,123,513,880**-unit net numerator for the matching paytable. Ante-based RTP rounds to Evolution's published **97.84%**. The seven-card evaluator also reconciles with published frequencies for all **133,784,560** seven-card sets. [Pay Table 3 counts](https://wizardofodds.com/games/casino-hold-em/) · [Evolution RTP](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=106) · [Seven-card frequencies](https://wizardofodds.com/games/poker/)

## All-round outcome decomposition

| Outcome | Exact deals | Net contribution per Ante |
| --- | ---: | ---: |
| Fold | 5,009,105,629,440 | −0.180094192 |
| Played, dealer unqualified | 5,716,969,504,344 | +0.214850646 |
| Qualifying win | 7,569,459,016,824 | +0.897115783 |
| Qualifying loss | 8,839,680,291,812 | −0.953448695 |
| Qualifying tie | 678,595,581,580 | 0 |
| **Total** | **27,813,810,024,000** | **−0.021576458** |

## Conditional examples

Each row holds the two player cards and flop fixed. Play EV includes the original Ante. Fold EV is −1 in every row.

| Hole cards | Flop | Play EV per Ante | Optimal action |
| --- | --- | ---: | --- |
| 2♣ 7♦ | A♠ K♥ Q♥ | −1.504717854 | Fold |
| 2♣ 7♦ | 2♦ 2♥ 7♣ | +4.233438922 | Play |
| A♠ K♠ | Q♠ J♠ 2♦ | +5.560574291 | Play |
| A♠ K♦ | Q♠ J♠ 2♦ | +0.481041684 | Play |

Changing the flop turns the same 7–2 holding into a full house. Changing king of spades to king of diamonds on Q♠ J♠ 2♦ removes the immediate four-card royal-flush draw, which changes EV even when the action stays the same.
