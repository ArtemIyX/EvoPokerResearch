<div align="center">
  <h1>Ultimate Texas Hold’em</h1>
  <p>Exact main-game strategy, seeded Monte Carlo, and finite-bankroll risk.</p>
  <p>
    <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599C">
    <img alt="CMake" src="https://img.shields.io/badge/build-CMake-064F8C">
    <img alt="Gambling research" src="https://img.shields.io/badge/GAMBLING-research-B45309">
    <img alt="10 million seeded Monte Carlo rounds" src="https://img.shields.io/badge/Monte%20Carlo-10M-087D70">
    <img alt="Exact optimal main-game house edge: 2.184971% per Ante" src="https://img.shields.io/badge/CASINO%20EDGE-2.184971%25%20per%20Ante-B91C1C">
  </p>
  <p><a href="docs/README.md">Conclusions and charts</a> · <a href="docs/rules.md">Rules</a> · <a href="docs/report.md">Numerical report</a></p>
  <img src="docs/images/preflop-strategy.png" width="760" alt="Exact 169-hand preflop strategy. Dark cells raise 4× and light cells check. Each cell gives the EV gap in Ante units.">
</div>

Ultimate Texas Hold’em is a real-money gambling game. This project studies the main wagers under Evolution’s paytable. Optimal play loses **0.021849714 Ante units per deal** on average. That is a casino edge of **2.184971% per Ante**, **1.092486% per opening stake**, or **0.526219% per total stake**.

Optimal play raises 4× with **69** of the 169 starting-hand classes and checks **100**. Waiting is valuable when the next cards can improve a decision. Forcing every hand to wait also gives up earlier, larger raises. The exact casino edge rises to **15.496843% per Ante** when forced to wait until the flop and **32.033385%** when forced to wait until the river.

<div align="center">
  <img src="docs/images/bankroll-sessions.png" width="760" alt="Bankroll percentiles and cumulative stop rates for three strategies over 10,000 rounds from a starting balance of 100 units.">
</div>

With a 100-unit starting balance and a six-unit reserve, **9,083 of 10,000** optimal-play sessions stopped by round 10,000 in the seeded bankroll experiment. See the [bankroll method and checkpoints](docs/README.md#100-unit-bankroll), [hand frequencies](docs/README.md#final-hand-frequencies), and [payoff distribution](docs/README.md#net-payoff-distribution).

## Build and reproduce

Run from the repository root in PowerShell.

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure

$uth = './out/release/ultimate-texas-holdem/Release/ultimate_texas_holdem.exe'
$policy = "out/uth-policy-$(git rev-parse --short HEAD)"
$runs = 'out/uth-runs'
& $uth exact --output-dir $policy --workers 16
& $uth frequencies --output-dir $policy
foreach ($rounds in 10000, 1000000, 10000000) {
    $workers = if ($rounds -eq 10000) { 1 } else { 16 }
    & $uth simulate --policy-dir $policy --rounds $rounds --seed 42 --workers $workers --output-dir $runs
}
python -B ultimate-texas-holdem/tools/generate_report.py --exact-dir $policy --simulation-dir $runs --output out/uth-report.md
python -B ultimate-texas-holdem/tools/generate_charts.py --exact-dir $policy --simulation-dir $runs --output out/uth-charts
```

The report uses Python 3 and its standard library. Charts also use NumPy and Matplotlib.
