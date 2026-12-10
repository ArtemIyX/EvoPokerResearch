<div align="center">
  <h1>Casino Hold’em research conclusions</h1>
  <p>
    <a href="../README.md#build-and-reproduce"><img src="https://img.shields.io/badge/C%2B%2B-20-314F9C" alt="C++20"></a>
    <a href="../README.md#build-and-reproduce"><img src="https://img.shields.io/badge/CMake-3.22%2B-3D5277" alt="CMake 3.22 or newer"></a>
    <a href="simulation-results.md"><img src="https://img.shields.io/badge/Report-10M_rounds-08766B" alt="10 million simulated rounds"></a>
    <a href="rules.md"><img src="https://img.shields.io/badge/GAMBLING-9F2732" alt="Gambling game"></a>
    <a href="#why-the-casino-has-an-edge"><img src="https://img.shields.io/badge/CASINO_EDGE-2.157646%25_of_Ante-9E581C" alt="Exact casino edge, rounded to 2.157646 percent of Ante"></a>
  </p>
  <p><a href="rules.md">Rules</a> &middot; <a href="exact-results.md">Exact strategy</a> &middot;
     <a href="report.md">Full report</a> &middot; <a href="#bankroll-over-10000-rounds">Bankroll</a></p>
</div>

> **Research only.** You stake an Ante before seeing the cards. The random deal determines the available decision and payout, and individual sessions vary. Even with optimal Play/Fold, the modeled long-run player return is negative.

## Why the casino has an edge

Optimal flop-aware play gives the casino **2.157645836% of Ante** or **0.817348413% of total main stakes**. A fold costs one Ante and occurs on **18.01%** of rounds. Continuing exposes three units to a qualifying loss. The wins against both qualifying and nonqualifying dealers recover most of those losses, leaving **−0.021576458** Ante units per round. [Exact outcome decomposition](exact-results.md#all-round-outcome-decomposition)

The flop lets the player recognize when a cheap fold saves more than continuing. Without that information, the best hole-only strategy plays roughly **99.10%** of hands and loses **7.881360% per Ante**. With the flop, it plays **81.99%** and loses **2.157646%**. The information is worth **0.057237139 Ante units per round**.

For 2♣ 7♦, Play EV is **−1.504718** on A♠ K♥ Q♥ and **+4.233439** on 2♦ 2♥ 7♣. Fold always costs one unit, so the exact action changes from Fold to Play. [Conditional EV and proof](exact-results.md#conditional-examples)

## Bankroll over 10,000 rounds

Each of 10,000 sessions starts with **100 units** and uses optimal flop-aware play, a fixed one-unit Ante, and no side wagers. A session stops below **three units**, the amount required to cover the next Ante and possible Play. The simulation holds stopped balances at zero, one or two units. No top-ups are modeled.

<div align="center">
  <a href="images/bankroll-sessions.png"><img src="images/bankroll-sessions.png" width="790" alt="The median balance drops to two units and 88.84 percent of sessions have stopped by 10,000 rounds"></a>
</div>

| By round | Median balance | Middle 80% of balances | Sessions stopped |
| ---: | ---: | ---: | ---: |
| 1,000 | 73 | 1–184 | 30.66% |
| 5,000 | 2 | 0–205 | 76.74% |
| 10,000 | 2 | 0–92 | 88.84% |

Each active round draws from the exact integer payoff histogram using NumPy PCG64 seed `42`. The top panel shows the first four sampled sessions, the median and the 10th to 90th percentiles. The bottom panel shows accumulated stops. [Chart generator](generate_charts.py) · [Exact payoff counts](report.md#optimal-flop-policy-payoff-counts)

## Hand chances and payoffs

The hand chart counts each **final seven-card set** once, even if the player would fold. The payoff chart uses the exact policy on complete deals. Its highest net win is **+102** units and its largest loss is **−3** units. [Frequency and payoff tables](report.md#final-player-hand-frequency)

<div align="center">
  <a href="images/hand-probabilities.png"><img src="images/hand-probabilities.png" width="790" alt="Exact final seven-card hand probabilities by category, from high card to royal flush"></a>
  <a href="images/net-payoff-distribution.png"><img src="images/net-payoff-distribution.png" width="790" alt="Log-scale exact outcome probabilities from a three-unit loss to a 102-unit win"></a>
</div>

## Documentation

| Document | What it covers |
| --- | --- |
| [Game rules](rules.md) | Cards, qualification, paytable, settlement and the unresolved Bonus interpretation |
| [Exact results](exact-results.md) | Optimal strategy, denominator reconciliation, flop value and hand examples |
| [Seeded simulations](simulation-results.md) | 10k, 1M and 10M runs and uncertainty |
| [Full report](report.md) | Policy, frequency and payoff tables from the CLI |
| [Performance benchmarks](performance-benchmarks.md) | Timings, profiling and result parity |
| [Implementation plan](implementation-plan.md) | Research phases and their verification gates |
| [Project README](../README.md) | CMake, CTest and CLI reproduction commands |
