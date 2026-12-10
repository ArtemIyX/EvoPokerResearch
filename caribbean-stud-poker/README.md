<div align="center">
  <h1>Caribbean Stud Poker</h1>
  <p>
    <a href="#build-and-test"><img src="https://img.shields.io/badge/C%2B%2B-20-314F9C" alt="C++20"></a>
    <a href="#build-and-test"><img src="https://img.shields.io/badge/CMake-3.22%2B-3D5277" alt="CMake 3.22 or newer"></a>
    <a href="docs/simulation-results.md"><img src="https://img.shields.io/badge/Report-10M_rounds-08766B" alt="Report based on 10 million simulated rounds"></a>
    <a href="docs/rules.md"><img src="https://img.shields.io/badge/GAMBLING-9F2732" alt="Gambling game"></a>
    <a href="docs/README.md#why-the-casino-has-an-edge"><img src="https://img.shields.io/badge/CASINO_EDGE-3.703678181%25_of_Ante-9E581C" alt="Exact casino edge, 3.703678181 percent per Ante"></a>
  </p>
  <p>
    <a href="docs/README.md">Research conclusions</a> &middot;
    <a href="docs/rules.md">Rules</a> &middot;
    <a href="docs/exact-results.md">Exact results</a> &middot;
    <a href="docs/simulation-results.md">Monte Carlo</a>
  </p>
</div>

> **Research only.** Caribbean Stud Poker is a gambling game. You commit an Ante before the cards are dealt and can lose money even with optimal decisions. The long-run player EV under the modeled rules is **−0.037036782 Ante units per round**.

## Research conclusions

The dealer's upcard helps the player decide when to commit two more Ante units. Exact optimal play with that information gives a **3.703678181% edge per Ante** and a **1.811524055% edge per total main-game stake**. Folds cost one Ante, and a loss to a qualifying dealer costs three. The game's payouts recover most of those losses in aggregate and leave a negative expected return. [Outcome breakdown](docs/README.md#why-the-casino-has-an-edge)

In the bankroll example, **96.60%** of simulated sessions starting with 100 units stopped by round 10,000. The stopping rule requires three units to open another round and cover both main wagers. [Bankroll assumptions and results](docs/README.md#bankroll-over-10000-rounds)

<div align="center">
  <a href="docs/README.md#bankroll-over-10000-rounds"><img src="docs/images/bankroll-sessions.png" width="790" alt="Simulated 100-unit bankrolls with a median of two units and a 96.60 percent stopping rate at 10,000 rounds"></a>
</div>

## Build and test

Use CMake 3.22 or newer and a C++20 toolchain. Run from the repository root. The executable path below is for a Windows multi-config build. For a single-config build, look directly in `out/release/caribbean-stud-poker/`.

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure

$stud = './out/release/caribbean-stud-poker/Release/caribbean_stud_poker.exe'
$policy = './out/caribbean-policy.bin'
& $stud --help
& $stud exact --policy-out $policy
& $stud solve 12 24 35 45 1 6
& $stud simulate --policy-file $policy --rounds 10000 --seed 42
```

Link against the `caribbean_stud_poker_rules` CMake target for the evaluator, settlement rules, exact analysis and seeded simulation. [Implementation plan](docs/implementation-plan.md)
