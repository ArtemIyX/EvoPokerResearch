# Evolution 2 Hand Casino Hold’em rules

This research models the uncapped main wagers in Evolution v2.7.4. The table uses one shuffled 52-card deck per round. Place an Ante on one or both positions before the deal. Each active position can Fold or add a Play bet of twice its own Ante after seeing the flop. Both positions use the same three flop cards, turn and river, and face the same dealer hole cards. Players and dealer each make the best five-card hand from seven available cards. [Evolution deal rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=107) · [Casino Time table description](https://www.casinotime.ca/blog/how-to-play-evolutions-2-hand-casino-holdem)

## Main wagers

Settlement is per active position. The dealer qualifies with a pair of fours or stronger. Let **A** be the net Ante payout multiplier for the player's final hand.

| Outcome | Ante net | Play net |
| --- | ---: | ---: |
| Fold | −1 | 0 |
| Play against a nonqualifying dealer | +A | 0 |
| Qualifying win | +A | +2 |
| Qualifying loss | −1 | −2 |
| Qualifying tie | 0 | 0 |

The Ante net odds are 100 for royal flush, 20 for other straight flush, 10 for quads, 3 for full house, 2 for flush and 1 for straight or weaker. Dealer qualification takes precedence over comparing the two hands. The two-unit Play stake pushes on nonqualification. [Evolution settlement and paytable](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=110)

## Visibility and stake models

Both active positions have face-up hole cards. Published sources establish per-hand folding. The sources checked leave display of the unbet pair in single-position mode ambiguous, including whether the display changes when the other position folds. The primary two-position model holds the initially visible cards available at the flop. The one-position control hides the other pair, reproducing the single-hand table marginal. Results with an unbet but visible pair are explicitly conditional on that modeled display. A hand with no Ante is inactive. [Evolution product description](https://games.evolution.com/live-casino/live-poker/2-hand-casino-holdem/) · [Rules and gameplay](https://www.casinotime.ca/blog/how-to-play-evolutions-2-hand-casino-holdem)

The main comparison uses one two-unit Ante versus two one-unit Antes. The comparison assumes enough funds to take either legal action at the flop. The finite-bankroll model stops below six units before opening a new round.

Evolution publishes 97.84% theoretical Ante RTP and 93.74% Bonus RTP. The document gives no information policy for the Ante figure. The optional AA+ Bonus uses each wagered position's two hole cards and flop and continues after Fold per the two-hand rules. The research results cover main wagers. [Evolution RTP disclosure](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=111)

[Implementation plan](implementation-plan.md)
