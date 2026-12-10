# Evolution Ultimate Texas Hold’em rules

The research model uses the uncapped main wagers in Evolution’s v2.7.4 rules, a fresh standard 52-card deck each round, one player, one dealer and no extra visible cards. The player competes against the dealer. Each side makes its best five-card poker hand from its own two cards and the five shared community cards. A hand may use zero, one or two of its hole cards. [Evolution deal rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=118)

## Wagers and decisions

The player posts a one-unit Ante, and the game automatically posts a one-unit Blind. The player can also place an optional Trips wager before the deal. The dealer's hole cards remain hidden until showdown. [Evolution deal rules](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=118)

| Decision | Cards visible to the player | Legal actions if no Play wager has been placed |
| --- | --- | --- |
| Preflop | Two player hole cards | Check, Play 3×, Play 4× |
| Flop | Player hole cards and three flop cards | Check, Play 2× |
| River | Player hole cards and all five community cards | Fold, Play 1× |

The turn and river are revealed before a single final decision. The Play multiplier measures units of the original Ante. Placing Play commits the main wagers to showdown with no further betting decision. Fold forfeits the Ante and Blind. [Evolution action description](https://games.evolution.com/live-casino/live-poker/ultimate-texas-holdem/) · [Evolution table help reproduction](https://www.livedealer.org/rules/evolution_texasholdem_rules.htm)

## Main settlement

The dealer qualifies with a pair or better. Qualification affects the Ante alone. Play and Blind settle against the best-five comparison, even when the dealer has only high card. Let `m` be the Play multiplier and `B` the Blind payout for the player's winning category. Entries below are net profit in Ante units, so a push is zero. [Evolution settlement table](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=121)

| Result | Ante | Blind | Play | Main stake |
| --- | ---: | ---: | ---: | ---: |
| Fold | −1 | −1 | 0 | 2 |
| Player wins, dealer qualifies | +1 | +B | +m | 2 + m |
| Player wins, dealer fails to qualify | 0 | +B | +m | 2 + m |
| Dealer wins and qualifies | −1 | −1 | −m | 2 + m |
| Dealer wins and fails to qualify | 0 | −1 | −m | 2 + m |
| Showdown tie | 0 | 0 | 0 | 2 + m |

A showdown tie pushes all main wagers for either qualification result. The Evolution quick-reference lists the qualifying tie row. The standard scoring table covers both. [Standard scoring rules](https://wizardofodds.com/games/ultimate-texas-hold-em/)

| Winning player category | Blind net in Ante units |
| --- | ---: |
| Royal flush | +500 |
| Other straight flush | +50 |
| Four of a kind | +10 |
| Full house | +3 |
| Flush | +1.5 |
| Straight | +1 |
| Below a straight | 0 |

The implementation represents main settlement in integer half-Ante units. For example, a flush Blind win is +3, Fold is −4, and a qualifying loss after Play 4× is −12. The full-deck river model has 45 unseen cards and 990 unordered dealer pairs. With no existing Play wager, compare the sum of Play 1× net over those pairs to `−4 × 990`. Fold on an exact tie. [Evolution Blind paytable](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=121)

## Optional Trips wager

Trips uses the player's final best five cards. It settles independently of dealer qualification, the showdown winner, and the player's decision to place Play or fold. The modeled schedule is Evolution’s listed table. [Evolution Trips rules and paytable](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=122)

| Player category | Net per unit of Trips |
| --- | ---: |
| Royal flush | +50 |
| Other straight flush | +40 |
| Four of a kind | +30 |
| Full house | +8 |
| Flush | +7 |
| Straight | +4 |
| Three of a kind | +3 |
| All other hands | −1 |

The independent seven-card benchmark for this schedule is EV `−4,679,700 / 133,784,560` per Trips unit and RTP about **96.5021%**. The numerator is the payoff-weighted sum of the reference category counts. [Trips Pay Table 3 and category counts](https://wizardofodds.com/games/ultimate-texas-hold-em/)

## EV, edge and RTP

Let `P` be total main-game net profit, `N` the number of rounds, and `S` the sum of the main stakes in Ante units. Count the Ante, Blind and any Play wager even when a wager pushes. The baseline uses one Ante unit each round. Trips is reported per Trips unit staked.

| Metric | Definition | Published standard-rule benchmark |
| --- | --- | ---: |
| Main EV per round | `P / N` | About −0.02185 Ante units |
| House edge per Ante | `−P / N` | About 2.185% |
| House edge per opening stake | `−P / (2 × N)` | About 1.0925% |
| House edge per total stake | `−P / S` | About 0.526% |

RTP is `1 − house edge` on the same denominator. Evolution v2.7.4 lists 97.82% under “Initial main bet” and 99.47% under “Total main bet.” The table help reproduction specifies that the 97.82% uses the Ante denominator. The two-unit opening stake therefore has about 98.9075% RTP using the standard reference. These are comparison benchmarks for the eventual full solver. [Evolution RTP disclosure](https://lottostar.co.za/terms-and-conditions/evolution-services.pdf#page=122) · [Evolution table help reproduction](https://www.livedealer.org/rules/evolution_texasholdem_rules.htm) · [Published main-game analysis](https://wizardofodds.com/games/ultimate-texas-hold-em/)

## Reproduce the river decision

Run from the repository root after building the Release preset.

```powershell
$uth = './out/release/ultimate-texas-holdem/Release/ultimate_texas_holdem.exe'
& $uth solve --street river --hole As Ks --board Qs Js 2d 3h Tc
& $uth solve --street river --hole 3c 5s --board 2d 2h 4d 4h 7d
```

| Player hole cards | Board | Play 1× EV in Ante units | Fold EV | Best action |
| --- | --- | ---: | ---: | --- |
| A♠ K♠ | Q♠ J♠ 2♦ 3♥ T♣ | +2.613131313 | −2 | Play |
| 3♣ 5♠ | 2♦ 2♥ 4♦ 4♥ 7♦ | −2.909090909 | −2 | Fold |

Both rows cover all 990 legal dealer pairs. The CLI also reports fixed 2×, 3× and 4× settlement values for wagers committed earlier in the round.

[Exact results and strategy comparison](exact-results.md) · [Implementation plan](implementation-plan.md)
