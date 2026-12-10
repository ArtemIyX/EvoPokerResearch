# Evolution Caribbean Stud Poker rules

> **Research only.** Caribbean Stud Poker is a gambling game. You can lose money even when playing optimally.

This specification models the Evolution ruleset published in [Evolution Game Rules v2.7.4, pages 128–134](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=128). The research baseline is one player against the dealer, using the published Play and 5+1 Bonus paytables with uncapped payouts. A different operator paytable, payout cap, or information available to the player requires a separate model.

## Deal and decisions

1. Place an Ante. Place the optional 5+1 Bonus or Jackpot wager before any cards are visible, where offered.
2. Deal from one standard 52-card deck without replacement. Give the player five cards and the dealer one face-up card and four face-down cards. Each round starts from a reshuffled deck.
3. The player's decision uses their five cards and the dealer's upcard. **Fold** forfeits the Ante. **Play** adds a wager equal to **twice the Ante**, for a total main-game stake of three Ante units. Some tables label Play as Call.
4. Reveal the dealer's four hidden cards and settle. Each side uses exactly its own five cards for the main game. The dealer's upcard is part of the dealer's hand. There are no community cards or draws.

The strategy model receives the player's cards and the dealer's upcard. Other players' cards, the dealer's hidden cards and outcomes of previous rounds are outside this model's decision information. [Evolution deal and side-bet rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=128)

## Hand ranking and ties

Compare category first, then compare the tie-break ranks in order, highest first when multiple ranks form a group. Suits carry equal rank. Equal category and tie-break ranks produce a tie.

| Category, strongest first | Tie-break ranks |
| --- | --- |
| Royal flush | Ace-high straight flush, tracked separately for payouts |
| Other straight flush | Highest card in the straight |
| Four of a kind | Quad rank, then kicker |
| Full house | Trip rank, then pair rank |
| Flush | All five ranks, descending |
| Straight | Highest card in the straight |
| Three of a kind | Trip rank, then two kickers |
| Two pair | Higher pair, lower pair, then kicker |
| One pair | Pair rank, then three kickers |
| High card | All five ranks, descending |

A flush beats a straight. A–2–3–4–5 is a five-high straight or straight flush. T–J–Q–K–A is ace-high. Other sequences cannot wrap around the ace. [Evolution winning hands](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=130)

## Dealer qualification and settlement

The dealer qualifies with any pair or higher, or with an unpaired high-card hand whose top two ranks are ace and king. A mixed-suit A–K–4–3–2 qualifies. A mixed-suit A–Q–J–T–9 falls short. Test qualification before comparing played hands.

All amounts below are net profit per one-unit Ante. Returned stakes count as zero profit. A folded hand never places the Play stake.

| Main-game outcome | Ante net | Play net | Total net |
| --- | ---: | ---: | ---: |
| Player folds | −1 | — | −1 |
| Player plays and dealer fails to qualify | +1 | 0 | +1 |
| Dealer qualifies and player wins | +1 | `+2m` | `1 + 2m` |
| Dealer qualifies and player loses | −1 | −2 | −3 |
| Dealer qualifies and ranks tie | 0 | 0 | 0 |

`m` is the net payout multiplier on the Play wager. A played straight that beats a qualifying dealer earns `1 + 2 × 5 = 11` units of net profit. The same hand earns one unit against a nonqualifying dealer. Equal nonqualifying hands still settle as dealer nonqualification. [Evolution settlement and paytable](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=132)

## Play and 5+1 Bonus paytables

The Play paytable applies when the dealer qualifies and loses. For **5+1 Bonus**, evaluate all six five-card subsets of the player's five cards plus the dealer's upcard and take the strongest. Settle the Bonus even if the player folds. The dealer's qualification and four hidden cards never affect the Bonus payout.

| Payout category | Play net odds | 5+1 Bonus net odds |
| --- | ---: | ---: |
| Royal flush | 100:1 | 1,000:1 |
| Other straight flush | 50:1 | 200:1 |
| Four of a kind | 25:1 | 100:1 |
| Full house | 10:1 | 20:1 |
| Flush | 7:1 | 15:1 |
| Straight | 5:1 | 10:1 |
| Three of a kind | 3:1 | 7:1 |
| Two pair | 2:1 | Loss |
| One pair or high card | 1:1 | Loss |

For example, the player's A♣ K♣ Q♣ J♣ 2♦ plus a T♣ dealer upcard pays 1,000:1 on the Bonus. The player's main-game hand in that deal is ace-king high. [Evolution Play and 5+1 Bonus paytables](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=133)

## Progressive Jackpot

The Jackpot is an optional pre-deal wager. Fixed prizes depend on the player's own five cards, with published example prizes of 3 for trips, 10 for a straight, 25 for a flush, 50 for a full house, 250 for quads and 2,500 for a non-royal straight flush, in the operator's displayed currency. A participating player's royal flush triggers the progressive prize, which is shared among eligible jackpot wagers in the winning game round. Folding the main hand does not disqualify a Jackpot wager.

The baseline research excludes Jackpot EV. Pricing it requires a specified stake, fixed prizes, progressive meter, eligible population and sharing rules. [Evolution Jackpot rules and payouts](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=129)

## Published cross-checks

Evolution publishes rounded theoretical RTP of **96.30%** for the main game, **98.19%** on total main-game wagers and **91.44%** for the 5+1 Bonus. The [exact results](exact-results.md) verify these figures and compare optimal play with and without the dealer upcard. [Evolution RTP disclosure](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=134)
