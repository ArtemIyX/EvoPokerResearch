# Evolution Casino Hold’em rules

The baseline `evolution-casino-holdem-v2.7.4-main` models the uncapped single-hand main wager from the Evolution v2.7.4 rules. Each round starts with a shuffled 52-card deck. One Ante is committed before the deal. The player sees two hole cards and the three-card flop. Fold forfeits the Ante. Play adds a second wager of twice the Ante. The turn and river complete the shared board, and the dealer reveals two hole cards. [Evolution deal rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=100)

Each side uses the best five of its seven available cards and may use zero, one or two hole cards. Standard five-card ranks apply, from high card to straight flush. Royal flush is recorded separately for payouts. Suits have equal rank. Compare category and all applicable kickers. Ace can play low in A–2–3–4–5.

## Main-game settlement

The dealer qualifies with a pair of fours or higher. Check qualification before comparing scores. With a one-unit Ante, let A be the Ante paytable odds from the player's final score.

| Result | Ante net | Play net |
| --- | ---: | ---: |
| Fold | −1 | 0 |
| Play and dealer fails to qualify | +A | 0 |
| Qualifying win | +A | +2 |
| Qualifying loss | −1 | −2 |
| Qualifying tie | 0 | 0 |

| Player's final hand | Ante odds |
| --- | ---: |
| Royal flush | 100:1 |
| Other straight flush | 20:1 |
| Four of a kind | 10:1 |
| Full house | 3:1 |
| Flush | 2:1 |
| Straight or lower | 1:1 |

Odds are net profit per stake. On nonqualification the Ante pays by rank even when the dealer would otherwise tie or beat the player. Evolution reports 97.84% theoretical Ante-basis RTP. [Evolution settlement and paytable](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=104) · [Published RTP](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=106)

## Optional wagers

The AA+ Bonus uses the two player hole cards and flop. Evolution v2.7.4 says both that the decision does not affect the Bonus and that Play is required to receive its payout. The deployed settlement on Fold remains unresolved. The independent unconditional AA+ table with the same listed payout odds gives about 93.60% RTP, while the Evolution document quotes 93.74%. These results use the main game only. Jumbo 7 requires a specified jackpot meter, eligibility and sharing model. [Evolution Bonus rules v2.7.4](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=100) · [Evolution rules, December 2024](https://cdpdf.hollywoodbets.net/GAMERULES/EvolutionGameRules30122024.pdf#page=142) · [Independent AA+ analysis](https://wizardofodds.com/games/casino-hold-em/)

[Implementation plan](implementation-plan.md)
