<div align="center">
  <h1>Evolution Poker Research</h1>
  <p>Six casino poker games, exact strategy analysis, and seeded simulations.</p>
  <p>
    <a href="#why-these-games-have-a-house-edge"><img src="https://img.shields.io/badge/GAMBLING-research-B45309" alt="Gambling research"></a>
    <a href="#results-at-a-glance"><img src="https://img.shields.io/badge/Games-6-295888" alt="Six games studied"></a>
    <a href="#how-we-verify-the-results"><img src="https://img.shields.io/badge/Monte%20Carlo-10M%20rounds-087D70" alt="Seeded Monte Carlo runs up to ten million rounds"></a>
    <a href="#build-and-test"><img src="https://img.shields.io/badge/C%2B%2B-20-00599C" alt="C++20"></a>
    <a href="#build-and-test"><img src="https://img.shields.io/badge/CMake-3.22%2B-064F8C" alt="CMake 3.22 or newer"></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-476650" alt="MIT license"></a>
  </p>
  <p><a href="#results-at-a-glance">Results</a> · <a href="#why-each-game-has-an-edge">Game-by-game conclusions</a> · <a href="#what-a-session-can-look-like">Bankroll example</a> · <a href="#build-and-test">Build and test</a></p>
</div>

> [!WARNING]
> **Research only.** These are real-money gambling games. Even the best modeled strategies have negative expected value. Individual sessions can end with substantial losses.

This repository models selected Evolution rulesets to measure where the casino’s advantage comes from and how much optimal decisions can recover.

## Why these games have a house edge

**The player and dealer can use the same hand rankings while facing different payouts.** On a symmetric deal, both would be equally likely to have the stronger hand before seeing any cards. The player commits an opening wager, gives it up on a fold, and may win less than the amount they could lose in some showdown outcomes. Dealer qualification, required wagers, and payout thresholds determine how those outcomes translate into profit.

> [!TIP]
> Check which rounds a win rate includes. In Three Card Poker, optimal play wins **51.50% of qualifying showdowns**, and those showdowns account for only **46.42% of all deals**. Expected value (EV) weights every outcome by its net payout, including folds, dealer nonqualification, and the Ante Bonus. The result is an expected loss of **3.37 units per 100 one-unit Antes**. [Outcome breakdown](three-card-poker/docs/README.md#why-the-casino-has-an-edge)

The Three Card Poker settlement flow shows how the same hand comparison can lead to different payouts. The amounts below are net profit in Ante units, before any Ante Bonus on a played hand.

```mermaid
flowchart TD
    Start["Post 1 unit as Ante and see your cards"] --> Choice{"Play or fold?"}
    Choice -->|Fold| Fold["Lose 1 unit"]
    Choice -->|Play| Stake["Post 1 more unit as Play"]
    Stake --> Qualifies{"Dealer qualifies?"}
    Qualifies -->|No| Nonqual["Win 1 unit and get Play stake back"]
    Qualifies -->|Yes| Compare{"Compare hands"}
    Compare -->|Player wins| Win["Win 2 units"]
    Compare -->|Dealer wins| Loss["Lose 2 units"]
    Compare -->|Tie| Push["Both stakes returned"]
```

## Results at a glance

A **house edge per Ante** of 2.04% means an expected loss of 2.04 units for every 100 Ante units posted. **House edge per total wagered** divides that same loss by everything staked, including additional bets and stakes returned on a push. In Ultimate Texas Hold’em the required Blind also counts toward the total. The table covers main wagers, including built-in payouts such as the Three Card Poker Ante Bonus. Optional side bets and jackpots have their own economics.

| Game | House edge per Ante | House edge per total wagered | Project and documentation |
| --- | ---: | ---: | --- |
| Three Card Poker | 3.372981% | 2.014672% | [README](three-card-poker/README.md) · [Docs](three-card-poker/docs/README.md) · [Report](three-card-poker/docs/report.md) |
| Caribbean Stud Poker | 3.703678% | 1.811524% | [README](caribbean-stud-poker/README.md) · [Docs](caribbean-stud-poker/docs/README.md) · [Exact results](caribbean-stud-poker/docs/exact-results.md) |
| Casino Hold’em | 2.157646% | 0.817348% | [README](casino-holdem/README.md) · [Docs](casino-holdem/docs/README.md) · [Report](casino-holdem/docs/report.md) |
| Two-Hand Casino Hold’em | 2.157646%  | 0.817348% | [README](two-hand-casino-holdem/README.md) · [Docs](two-hand-casino-holdem/docs/README.md) · [Report](two-hand-casino-holdem/docs/report.md) |
| Ultimate Texas Hold’em | 2.184971% | 0.526219% | [README](ultimate-texas-holdem/README.md) · [Docs](ultimate-texas-holdem/docs/README.md) · [Report](ultimate-texas-holdem/docs/report.md) |
| Texas Hold’em Bonus Poker | 2.036922% | 0.533491% | [README](texas-holdem-bonus-poker/README.md) · [Docs](texas-holdem-bonus-poker/docs/README.md) · [Report](texas-holdem-bonus-poker/docs/report.md) |

> [!IMPORTANT]
> The table uses exact enumeration. The Two-Hand row applies the single-hand policy to both positions and divides by the sum of both Antes. Using both pairs of hole cards gives a sampled estimate of **2.05849% per Ante**, with a **95% interval of 2.04469%–2.07229%**. [Two-Hand benchmark methodology](two-hand-casino-holdem/docs/report.md#conditional-exact-benchmark)

## Why each game has an edge

### Three Card Poker

The dealer needs queen-high or better to qualify. When the dealer falls short, a player who continued wins one Ante unit and gets their Play stake back. When a qualifying dealer wins, the player loses both bets. The net gains at showdown and from the Ante Bonus leave a shortfall after Ante losses on folds. Exact optimization agrees with the **Q–6–4** cutoff, including the switch from Fold on Q–6–3 to Play on Q–6–4. [Rules and strategy](three-card-poker/docs/README.md)

### Caribbean Stud Poker

The dealer’s exposed card changes the odds of qualification and which Play/Fold decision has higher EV. Even with that information, optimal play folds on **47.77%** of deals and loses the Ante on each. A nonqualifying dealer pays only the Ante and returns Play. A qualifying dealer that wins takes all three posted units. The qualifying wins and their hand-dependent payouts leave a net loss after those costs. [Exact settlement totals](caribbean-stud-poker/docs/exact-results.md#where-the-casino-edge-comes-from)

### Casino Hold’em

Seeing the flop makes the Play/Fold decision much more valuable. The player still pays one Ante before seeing any cards and must add two units to continue. A qualifying dealer that wins takes all three units. The Ante paytable and nonqualification wins recover part of the losses from folds and qualifying defeats. [Exact outcome decomposition](casino-holdem/docs/exact-results.md#all-round-outcome-decomposition)

### Two-Hand Casino Hold’em

Each position inherits the same wager and payout rules. With the single-hand policy on both, the expected loss per Ante stays the same even though the hands share the dealer and board. In the dual-visible model, seeing the second pair removes known cards from possible dealer hands and runouts. That extra information improves decisions, and the measured edge remains positive for the casino. [Exact control and dual-visible estimate](two-hand-casino-holdem/docs/report.md#conditional-exact-benchmark)

### Ultimate Texas Hold’em

Both Ante and Blind are required up front, and a fold loses both. A nonqualifying dealer pushes the Ante. The Blind also pushes on a player win below a straight. The staged Play bet earns positive EV under the optimal strategy, while the combined Ante and Blind losses are larger. [Wager contributions](ultimate-texas-holdem/docs/README.md#why-the-casino-has-an-edge)

### Texas Hold’em Bonus Poker

A player win pays posted Play bets even money, but the Ante only pays on a winning straight or better. It pushes on other wins and loses on a fold or dealer win. The exact Ante loss averages **0.411959** units per deal, while the preflop, flop, and turn bets together gain about **0.391590**. Timely optional bets recover much of the loss. Forcing both later checks raises the edge to **37.8070% per Ante**, even after reoptimizing preflop. [Wager results and forced-check comparison](texas-holdem-bonus-poker/docs/report.md#how-much-the-optional-bets-are-worth)

<div align="center">
  <a href="texas-holdem-bonus-poker/docs/report.md#how-much-the-optional-bets-are-worth"><img src="texas-holdem-bonus-poker/docs/images/forced-checks.png" width="760" alt="Texas Hold’em Bonus Poker house edge rises from 2.04% with optimal play to 37.81% with both optional bets forced to check."></a>
</div>

## What a session can look like

A house edge describes the average loss across many rounds. Individual sessions can end above their starting balance or fall below the amount needed to cover the next round’s bets.

In the Texas Hold’em Bonus Poker bankroll experiment, **10,000 sessions** each start with **100 Ante units**. Every session uses the optimal policy’s exact payoff distribution and stops when the balance falls below the **five units** needed to cover all legal wagers. By 10,000 rounds, **8,901 sessions had stopped** and **1,033 balances remained above 100**. The percentile bands include stopped sessions at their ending balance. [Method and checkpoints](texas-holdem-bonus-poker/docs/README.md#100-unit-bankroll)

<div align="center">
  <a href="texas-holdem-bonus-poker/docs/README.md#100-unit-bankroll"><img src="texas-holdem-bonus-poker/docs/images/bankroll-sessions.png" width="800" alt="Sample paths and balance percentiles for sessions starting at 100 units, with the cumulative stop rate reaching 89.01% by round 10,000."></a>
</div>

## How we verify the results

```mermaid
flowchart LR
    Rules["Rules and paytables"] --> Policy["Solve for the best available action"]
    Policy --> Exact["Count outcomes and weight payouts"]
    Policy --> Replay["Replay independently dealt rounds"]
    Exact --> Report["Compare EV and house edge"]
    Replay --> Report
```

1. **Exact enumeration** counts legal deal histories and weights their net payouts. At each decision the solver uses only cards visible to the player. For multi-street games it includes the value of optimal later decisions when comparing earlier actions.
2. **Seeded Monte Carlo** replays the policies at 10,000, 1 million, and 10 million rounds. Reports compare EV, win rates, and hand frequencies with exact figures where available. Confidence intervals show the precision of the estimates.
3. **CTest** checks settlement, legal dealing, solver counts, and simulation or export behavior across the projects. The linked READMEs give the commands to reproduce each study.

## Build and test

Use a C++20 compiler and CMake 3.22 or newer. From the repository root:

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
```

See the [CMake presets](CMakePresets.json) and each project's README for executable paths, CLI arguments, and report regeneration.

## License

[MIT](LICENSE)
