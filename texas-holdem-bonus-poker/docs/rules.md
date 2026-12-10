# Texas Hold’em Bonus Poker rules

This project studies Evolution's main game with one player against the dealer and a freshly shuffled 52-card deck per round. Each side receives two private cards. Both use the same five-card board. A hand is the best five-card combination out of seven and may use zero, one or two hole cards.

## Deals and actions

Place a one-unit Ante before receiving cards. The dealer's hole cards remain hidden until showdown. [Evolution deal and betting rules](https://cdpdf.hollywoodbets.net/GAMERULES/EvolutionGameRules30122024.pdf#page=152)

| Decision | Cards visible to player | Operator bet label | Available actions |
| --- | --- | --- | --- |
| Preflop | Player's two hole cards | Flop | Fold and lose the Ante, or post two units |
| Flop | Hole cards and three flop cards | Turn | Check or post one unit |
| Turn | Hole cards, flop, and turn card | River | Check or post one unit |
| River | Hole cards and all five board cards | | Compare hands |

Betting and checking on the flop both lead to the same turn options. Total posted stake is one unit on a fold and three, four, or five units at showdown.

## Settlement

Payouts below describe net profit. A returned stake has zero net profit and counts as money wagered. [Evolution settlement table](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=117)

| Result | Ante net | Each placed Play wager |
| --- | ---: | --- |
| Player wins with straight or better | +1 unit | +1 unit per unit posted |
| Player wins with less than a straight | 0 | +1 unit per unit posted |
| Dealer wins | −1 unit | Lose the wager |
| Showdown tie | 0 | Return the stake |
| Preflop fold | −1 unit | No Play wagers placed |

Posted wagers settle directly from the comparison with the dealer. An ace can play high or as the low card of A–2–3–4–5. The reports list royal flushes separately from other straight flushes.

Evolution publishes 97.96% RTP when normalizing by the Ante and 99.47% when normalizing by total wagers. The main-game analysis excludes the optional starting-hand Bonus and progressive jackpot. [Evolution published RTP](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=118)
