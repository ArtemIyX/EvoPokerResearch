<div align="center">
  <h1>Three Card Poker research conclusions</h1>
  <p>
    <img src="https://img.shields.io/badge/C%2B%2B-20-314F9C" alt="C++20">
    <img src="https://img.shields.io/badge/CMake-3.22%2B-3D5277" alt="CMake 3.22 or newer">
    <a href="report.md"><img src="https://img.shields.io/badge/Report-10M_rounds-08766B" alt="Report based on 10 million simulated rounds"></a>
    <a href="rules.md"><img src="https://img.shields.io/badge/GAMBLING-9F2732" alt="Gambling game"></a>
    <a href="#why-the-casino-has-an-edge"><img src="https://img.shields.io/badge/CASINO_EDGE-3.372981%25_of_Ante-9E581C" alt="Casino edge from exact enumeration, 3.372981 percent per Ante"></a>
  </p>
  <p>
    <a href="rules.md">Game rules</a> &middot;
    <a href="report.md">Full report</a> &middot;
    <a href="#bankroll-over-10000-rounds">Bankroll simulation</a>
  </p>
</div>

> **Research only.** Three Card Poker is a gambling game. You can lose money even when you play optimally. These results describe long-run averages under the modeled rules. Individual hands and sessions can vary widely.

## Why the casino has an edge

Under Evolution's rules, the casino edge is **3.37% of Ante** with optimal Q–6–4 play. Across 100 rounds at one unit of Ante each, the player expects to lose **3.37 units**. Including the Play wagers brings expected total stakes to about 167.42 units, which makes the same loss **2.01% of all main-game stakes**.

Players using Q–6–4 win **51.50% of qualifying showdowns**. Those showdowns account for 46.42% of all deals. Folds account for another 32.58%, and each fold costs the Ante. The player makes back most of that loss through Ante wins when the dealer fails to qualify, a small net gain at qualifying showdowns, and the Ante Bonus. The exact sum is still **−0.033730 Ante units per round**. [Settlement rules](rules.md#main-wager-settlement) · [Main-game outcomes](report.md#main-outcomes)

| Optional wager | Exact hit rate | Casino edge |
| --- | ---: | ---: |
| Pair Plus | 25.61% | 4.49% |
| 6 Card Bonus | 7.28% | 8.56% |

The side-bet edges come from how often each hand occurs and what the paytable pays for it. Both side bets settle from the cards even when the player folds. [Paytables](rules.md) · [Wager economics](report.md#wager-economics)

## What Q–6–4 means

Play a hand ranked at least as high as queen-six-four high card. Compare high-card hands rank by rank, starting with the highest card. Every pair or stronger hand clears the threshold.

The solver averaged Play over all 18,424 possible dealer hands for each player hand. Fold always loses one Ante. Mixing Play and Fold produces a weighted average of their two EVs, so choosing the higher EV on every hand maximizes overall EV. Q–6–4 matches that choice on all **22,100** player hands under the modeled rules, with the dealer cards hidden. [Exact strategy comparison](report.md#exact-strategy-comparison)

### Hand-by-hand EV

Hands are ordered by poker rank. Each Play EV includes the Ante, Play, and any Ante Bonus, in units of the original Ante. Fold EV is always −1. The Q–6–3 and Q–6–4 examples both use three different suits.

| Example hand | Rank | Play EV | Fold EV | Higher-EV action |
| --- | --- | ---: | ---: | --- |
| 7♣ 4♦ 2♥ | High card | −1.137647 | −1.000000 | Fold |
| Q♣ 6♦ 3♥ | High card | −1.002551 | −1.000000 | Fold |
| Q♣ 6♦ 4♥ | High card | −0.993378 | −1.000000 | Play |
| A♣ J♦ 8♥ | High card | +0.464394 | −1.000000 | Play |
| 7♣ 7♦ 2♥ | Pair | +0.948383 | −1.000000 | Play |
| A♣ J♣ 8♣ | Flush | +1.526379 | −1.000000 | Play |
| 7♣ 6♦ 5♥ | Straight | +2.608825 | −1.000000 | Play |
| 7♣ 7♦ 7♥ | Three of a kind | +5.701314 | −1.000000 | Play |
| 7♣ 6♣ 5♣ | Straight flush | +6.706795 | −1.000000 | Play |
| A♠ K♠ Q♠ | Mini Royal | +6.634933 | −1.000000 | Play |

The cutoff comes from comparing losses on close hands. With Q♣ 6♦ 3♥, Fold loses less. With Q♣ 6♦ 4♥, Play loses less. Conditional EV also depends on which cards are left for the dealer. In these examples, the dealer fails to qualify **36.47%** of the time against Mini Royal and **28.72%** against 7♣ 6♣ 5♣. A nonqualifying dealer returns the Play stake and pays one Ante unit. A qualifying dealer that loses pays both wagers. The net effect in this comparison is slightly lower Play EV for Mini Royal. [Settlement rules](rules.md#main-wager-settlement)

## Exact results and simulation

The exact result comes from **407,170,400** equally likely player–dealer assignments. The 10-million-round simulation estimated a **3.30%** Ante edge, with an approximate 95% interval of **3.20%–3.40%**. That interval contains the exact **3.37%**. [Full report](report.md)

## Bankroll over 10,000 rounds

Each of the **10,000 simulated sessions** starts with **100 units** and bets a fixed **one-unit Ante** using Q–6–4, with no side bets or top-ups. Play costs one extra unit when chosen. A session stops as soon as its balance drops below **two units**, because the player can no longer cover both wagers for the next round. The chart holds stopped balances at their remaining value of zero or one unit.

<div>
  <p>
    <a href="images/bankroll-sessions.png"><img src="images/bankroll-sessions.png" width="800" alt="Bankroll fan chart with example paths and cumulative stopping rates. The median balance is 66 units at round 1,000 and one unit at round 10,000, when 97.28 percent of sessions have stopped."></a>
  </p>


| By round | Median balance | Middle 80% of balances | Sessions stopped |
| ---: | ---: | ---: | ---: |
| 1,000 | 66 units | 1–132 units | 16.14% |
| 5,000 | 1 unit | 0–66 units | 84.42% |
| 10,000 | 1 unit | 0–1 unit | **97.28%** |

</div>
The simulation draws each played round independently from the exact Q–6–4 net payoff distribution, using PCG64 with seed `42`. The top panel shows the first four sessions, plus percentiles across all sessions at each checkpoint. The shaded band shows how balances vary across sessions. The lower panel counts sessions that have already stopped. These percentages apply to this starting balance, stake, and stopping rule. [Exact outcome and payout data](report.md)

## Probability of each hand

The probabilities are exact across **22,100** equally likely player hands. Mini Royal is suited A–K–Q. The chart separates its **4** hands from the **44** other straight flushes, so each hand appears once.

<div>
  <p>
    <a href="images/hand-probabilities.png"><img src="images/hand-probabilities.png" width="800" alt="Exact player hand probabilities: high card 74.3891%, pair 16.9412%, flush 4.9593%, straight 3.2579%, three of a kind 0.2353%, other straight flush 0.1991%, and Mini Royal 0.0181%."></a>
  </p>
</div>

[Exact counts and simulated frequencies](report.md#player-hand-frequencies)

## Documentation

| Document | What it covers |
| --- | --- |
| [Game rules](rules.md) | Hand rankings, dealer qualification, settlement, and paytables |
| [Exact vs. simulated report](report.md) | Win rates, hand frequencies, player EV, house edge, and confidence intervals |
| [Seeded simulation results](simulation-results.md) | Smoke and production runs, sample precision, and differences from exact results |
| [Performance benchmarks](performance-benchmarks.md) | Before-and-after timings, worker scaling, and result parity |

## House edge chart

<div>
  <p>
    <a href="report.md#wager-economics"><img src="images/house-edge.png" width="800" alt="Exact and simulated house edge for the main game, Pair Plus, the 6 Card Bonus, and all wagers combined"></a>
  </p>
</div>
