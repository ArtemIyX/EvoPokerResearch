<div align="center">
  <h1>Texas Hold’em Bonus Poker</h1>
  <p>Exact main-game strategy, seeded Monte Carlo, and finite-bankroll risk.</p>
  <p>
    <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599C">
    <img alt="CMake" src="https://img.shields.io/badge/build-CMake-064F8C">
    <img alt="Gambling research" src="https://img.shields.io/badge/GAMBLING-research-B45309">
    <img alt="10 million seeded Monte Carlo rounds" src="https://img.shields.io/badge/Monte%20Carlo-10M-087D70">
    <img alt="Exact optimal main-game house edge, 2.036922% per Ante" src="https://img.shields.io/badge/CASINO%20EDGE-2.036922%25%20per%20Ante-B91C1C">
  </p>
  <p><a href="docs/README.md">Conclusions and charts</a> · <a href="docs/rules.md">Rules</a> · <a href="docs/report.md">Numerical report</a> · <a href="docs/performance.md">Benchmarks</a></p>
  <img src="docs/images/preflop-strategy.png" width="720" alt="All 169 starting-hand classes, with the exact continuation EV margin over folding.">
</div>

**Research only.** Texas Hold’em Bonus Poker is a real-money gambling game. Under Evolution’s main-game rules, optimal play loses **0.020369 Ante units per deal** on average. The house edge is **2.036922% per Ante** or **0.533491% per total amount wagered**. These rates use the same total loss and different denominators. [Rules](docs/rules.md) · [Exact and simulated results](docs/report.md#expected-value-and-house-edge)

The Ante costs one unit to enter. A dealer win takes the Ante, a player win below a straight pushes it, and only a winning straight or better pays it. The optional bets have positive EV when used selectively, but the gains leave a net loss after including the Ante. Forcing a flop check raises the Ante edge to **18.4099%**. Forcing a turn check raises it to **21.8009%**. [Wager contributions](docs/report.md#wager-contributions) · [Forced checks](docs/report.md#how-much-the-optional-bets-are-worth)

<div align="center">
  <img src="docs/images/bankroll-sessions.png" width="760" alt="Sample balances, cohort percentiles, and stop rates in 10,000 sessions starting at 100 units.">
</div>

With a five-unit reserve, **8,901 of 10,000** sessions stopped by round 10,000. A positive or negative session can diverge from the long-run EV. [Bankroll method and checkpoints](docs/README.md#100-unit-bankroll) · [Hand frequencies](docs/README.md#hand-frequencies)

## Build and reproduce

Run from the repository root in PowerShell. These executable paths use the Visual Studio generator.

```powershell
cmake -S . -B build
cmake --build build --config Release --target thbp_cli thbp_tests
ctest --test-dir build -C Release -L thbp --output-on-failure

$cli = "build/texas-holdem-bonus-poker/Release/thbp_cli.exe"
& $cli turn As Ad 2c 3c 4c 5c
& $cli flop As Ad 2c 3c 4c
& $cli exact 8 out/thbp/exact
foreach ($rounds in 10000, 1000000, 10000000) {
    & $cli simulate out/thbp/exact/policy.bin $rounds 42 "out/thbp/$rounds"
}
```

The exact run writes full weighted counts, `hands.csv` with preflop choices for every policy, and a binary policy used by the simulator. The optional last argument to `exact` limits the number of canonical flop partitions for a smoke run. Partial exports display coverage and produce no policy binary.

```powershell
$project = "texas-holdem-bonus-poker"
python -B "$project/tools/generate_report.py" `
    --exact out/thbp/exact/exact.json --hands out/thbp/exact/hands.csv `
    --simulation out/thbp/10000/simulation.json `
    --simulation out/thbp/1000000/simulation.json `
    --simulation out/thbp/10000000/simulation.json --output out/thbp/report

python -m venv out/thbp/plots
$plots = "out/thbp/plots/Scripts/python.exe"
& $plots -m pip install -r "$project/tools/requirements-charts.txt"
& $plots -B "$project/tools/generate_charts.py" --exact out/thbp/exact/exact.json `
    --hands out/thbp/exact/hands.csv --output out/thbp/report
```

A standalone configuration also works with `cmake -S texas-holdem-bonus-poker -B out/thbp-standalone`. Run the same build targets and CTest label from that build directory.
