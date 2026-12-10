<div align="center">
  <h1>Caribbean Stud Poker research conclusions</h1>
  <p>
    <a href="../README.md#build-and-test"><img src="https://img.shields.io/badge/C%2B%2B-20-314F9C" alt="C++20"></a>
    <a href="../README.md#build-and-test"><img src="https://img.shields.io/badge/CMake-3.22%2B-3D5277" alt="CMake 3.22 or newer"></a>
    <a href="simulation-results.md"><img src="https://img.shields.io/badge/Report-10M_rounds-08766B" alt="Report based on 10 million simulated rounds"></a>
    <a href="rules.md"><img src="https://img.shields.io/badge/GAMBLING-9F2732" alt="Gambling game"></a>
    <a href="#why-the-casino-has-an-edge"><img src="https://img.shields.io/badge/CASINO_EDGE-3.703678181%25_of_Ante-9E581C" alt="Exact casino edge, 3.703678181 percent per Ante"></a>
  </p>
  <p>
    <a href="rules.md">Rules</a> &middot;
    <a href="exact-results.md">Exact strategy</a> &middot;
    <a href="simulation-results.md">Monte Carlo</a> &middot;
    <a href="#bankroll-over-10000-rounds">Bankroll</a>
  </p>
</div>

> **Research only.** Caribbean Stud Poker is a gambling game. You stake money before seeing the cards, and each payoff depends on a random deal. Strategy can reduce the expected loss. Individual rounds and sessions still vary widely.

## Why the casino has an edge

Under Evolution's modeled paytable, optimal play loses **0.037036782 Ante units per round**. At a fixed one-unit Ante, that is an expected loss of about **3.70 units per 100 rounds**. The player places the two-unit Play wager on **52.23%** of rounds, so average total main stakes are about **2.0445 units per round**. The same loss is **1.811524055%** of all main-game stakes.

Folding costs one unit and occurs on **47.77%** of deals. When the player continues, a nonqualifying dealer pays only the Ante and returns the Play wager. A qualifying dealer that wins takes all three units. Paytable wins and Ante-only wins recover most of the cost of folds and qualifying losses. The exact contributions show the remaining shortfall. [Exact settlement totals](exact-results.md#where-the-casino-edge-comes-from)

| Optimal upcard-aware play | Net per Ante across all rounds |
| --- | ---: |
| Folds | −0.477745239 |
| Played hands against a nonqualifying dealer | +0.227384820 |
| Qualifying wins | +0.623682519 |
| Qualifying losses | −0.410358882 |
| Qualifying ties | 0 |
| **Total player EV** | **−0.037036782** |

The separate **5+1 Bonus** has an exact **8.561408197%** edge per Bonus unit. The progressive jackpot depends on its live meter and sharing rules. [Side-bet rules](rules.md#play-and-51-bonus-paytables) · [Exact Bonus figures](exact-results.md#51-bonus)

## How the optimal strategy works

After seeing five player cards and the dealer upcard, average the `Play` payoff across the **163,185** equally likely dealer completions. A fold always loses one Ante. Choose the action with the higher conditional EV for each visible state. Each state contributes independently to overall EV, and mixing Play and Fold only averages their EVs.

For **A♣ K♦ J♥ 8♠ 3♣**, changing the visible dealer card flips the decision. With **8♣** showing, the player holds another eight, leaving fewer ways for the dealer to pair the upcard. The dealer fails to qualify more often in this example. [Complete strategy and example](exact-results.md#why-the-upcard-changes-the-decision)

| Dealer upcard | Play EV per Ante | Fold EV per Ante | Higher-EV action |
| --- | ---: | ---: | --- |
| 8♣ | −0.858828936 | −1 | Play |
| 2♣ | −1.017452584 | −1 | Fold |

Seeing the upcard reduces the exact Ante-based edge from **3.795696%** to **3.703678%**, a difference of **0.092017 percentage points**. The 10M-round simulation puts the upcard-aware edge at **3.623140%** per Ante, with a 95% interval of **3.477% to 3.769%** that contains the exact result. [Seeded results](simulation-results.md#main-game)

## Bankroll over 10,000 rounds

Each of **10,000 simulated sessions** starts with **100 units**, stakes a fixed **one-unit Ante**, uses the exact upcard-aware policy, and places no side bets. A session stops as soon as its balance drops below **three units**, the amount required to cover the next Ante and a possible two-unit Play. Stopped balances carry forward at zero, one or two units. No top-ups are modeled.

<div align="center">
  <a href="images/bankroll-sessions.png"><img src="images/bankroll-sessions.png" width="790" alt="Fan chart of 10,000 bankroll sessions, with four example paths, median and middle 80 percent. By round 10,000, 96.60 percent have stopped."></a>
</div>

| By round | Median balance | Middle 80% of balances | Sessions stopped |
| ---: | ---: | ---: | ---: |
| 1,000 | 58 units | 1–160 units | 33.35% |
| 5,000 | 2 units | 0–86 units | 86.37% |
| 10,000 | 2 units | 0–2 units | **96.60%** |

The chart uses NumPy PCG64 with seed `42` and independently draws each active session's per-round return from the exact payoff distribution below. The top panel includes the first four sampled sessions, the median and the 10th to 90th percentiles across all sessions. The lower panel tracks cumulative stops. These results apply to the stated starting balance, fixed stakes and stopping rule.

## Exact hand chances

The chart counts each of the **2,598,960** equally likely player hands once. A royal flush is counted separately from the other straight flushes. High card occurs in **50.12%** of deals, while just **four** of the possible hands are royal flushes. [Exact five-card counts](implementation-plan.md#phase-2--evaluation-settlement-and-combinatorial-oracles)

<div align="center">
  <a href="images/hand-probabilities.png"><img src="images/hand-probabilities.png" width="790" alt="Exact five-card hand probabilities on a log scale. High card 50.12 percent, one pair 42.26 percent, two pair 4.75 percent, trips 2.11 percent, straight 0.39246 percent, flush 0.19654 percent, full house 0.14406 percent, quads 0.02401 percent, other straight flush 0.00139 percent, royal flush 0.00015 percent."></a>
</div>

## One-round payoff distribution

The distribution covers **19,933,230,517,200** equally likely deals under optimal upcard-aware play, with a one-unit Ante and no side bets. Losses of **one or three units** occur on about **61.45%** of rounds combined. Rare high payoffs account for the long positive tail.

<div align="center">
  <a href="images/net-payoff-distribution.png"><img src="images/net-payoff-distribution.png" width="790" alt="Exact chances of the possible net results, from a three-unit loss to a 201-unit win. The most common result is a one-unit loss at about 47.8 percent."></a>
</div>

<details>
<summary>Exact payoff counts used for the payoff and bankroll charts</summary>

| Net change in Ante units | Exact deal count |
| ---: | ---: |
| −3 | 2,726,592,727,512 |
| −1 | 9,523,005,974,460 |
| 0 | 321,623,100 |
| +1 | 4,532,514,033,720 |
| +3 | 2,343,248,003,808 |
| +5 | 488,012,139,360 |
| +7 | 234,242,908,320 |
| +11 | 43,805,516,100 |
| +15 | 21,856,990,280 |
| +21 | 16,624,475,280 |
| +51 | 2,832,435,800 |
| +101 | 156,929,720 |
| +201 | 16,759,740 |

</details>

## Documentation

| Document | What it covers |
| --- | --- |
| [Game rules](rules.md) | Five-card ranks, dealer qualification, settlement and paytables |
| [Exact results](exact-results.md) | Proof of optimal Play/Fold, policy comparisons and casino edge |
| [Seeded simulations](simulation-results.md) | 10k, 1M and 10M rounds, confidence intervals and exact comparisons |
| [Implementation plan](implementation-plan.md) | CMake phases and verification gates |
| [Project README](../README.md) | Build, test and CLI commands |
