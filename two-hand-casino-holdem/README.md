<div align="center">
  <h1>2 Hand Casino Hold’em</h1>
  <p>Expected value, card removal, and bankroll risk with one shared dealer.</p>
  <p>
    <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599C">
    <img alt="CMake" src="https://img.shields.io/badge/build-CMake-064F8C">
    <img alt="Gambling research" src="https://img.shields.io/badge/GAMBLING-research-B45309">
    <img alt="10 million seeded Monte Carlo rounds" src="https://img.shields.io/badge/Monte%20Carlo-10M-087D70">
    <img alt="Exact casino edge when ignoring the other hand: 2.157646% of Ante" src="https://img.shields.io/badge/CASINO%20EDGE%20%28ignore%20other%20pair%29-2.157646%25%20of%20Ante-B91C1C">
  </p>
  <p><a href="docs/README.md">Conclusions and charts</a> · <a href="docs/rules.md">Rules</a> · <a href="docs/report.md">Numerical report</a></p>
  <img src="docs/images/bankroll-sessions.png" width="760" alt="Bankroll percentiles and cumulative stop rates with a 100-unit starting balance">
</div>

This is a research simulator for a real-money gambling game. The study covers the uncapped main wagers. When each position ignores the other pair, its exact expected loss is **2.157646% of the original Ante**. The second pair can improve flop decisions because those two known cards are unavailable to the dealer and runout. The held-out conditional study still estimates a house edge with both pairs visible.

Splitting the same two units of initial stake reduces round variance in the seeded run. The shared board and dealer make the hands positively correlated. A profitable hand can coexist with a losing round.

## Build and reproduce

Run from the repository root in PowerShell.

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure

$holdem = './out/release/two-hand-casino-holdem/Release/two_hand_casino_holdem.exe'
& $holdem exact --policy-out out/two-hand-policy.bin --samples 1 --workers 16
& $holdem report --policy-file out/two-hand-policy.bin --seed 42 --output-dir out/two-hand-report --workers 16
python two-hand-casino-holdem/docs/generate_charts.py out/two-hand-report/simulation-10000000.json
```

The `exact` command writes the single-hand policy artifact. The `report` command runs the 8,192-state conditional benchmark and all three simulation sizes, then exports Markdown, JSON and CSV. Chart generation uses NumPy and Matplotlib.
