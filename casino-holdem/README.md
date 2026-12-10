<div align="center">
  <h1>Casino Hold’em</h1>
  <p>
    <a href="#build-and-reproduce"><img src="https://img.shields.io/badge/C%2B%2B-20-314F9C" alt="C++20"></a>
    <a href="#build-and-reproduce"><img src="https://img.shields.io/badge/CMake-3.22%2B-3D5277" alt="CMake 3.22 or newer"></a>
    <a href="docs/simulation-results.md"><img src="https://img.shields.io/badge/Report-10M_rounds-08766B" alt="10 million simulated rounds"></a>
    <a href="docs/rules.md"><img src="https://img.shields.io/badge/GAMBLING-9F2732" alt="Gambling game"></a>
    <a href="docs/exact-results.md"><img src="https://img.shields.io/badge/CASINO_EDGE-2.157646%25_of_Ante-9E581C" alt="Exact casino edge, rounded to 2.157646 percent of Ante"></a>
  </p>
  <p><a href="docs/README.md">Research conclusions</a> &middot;
     <a href="docs/rules.md">Rules</a> &middot;
     <a href="docs/report.md">Report</a></p>
</div>

> **Research only.** Casino Hold’em is a gambling game. Under the modeled Evolution main-game rules, optimal play loses **0.021576458 Ante units per round** in expectation.

A full exact enumeration covers **27,813,810,024,000** deals. The edge is **2.157645836% of Ante** with the flop visible and **7.881359778%** for optimal hole-only decisions. A 10-million-round seeded simulation estimated **2.191050%** with the flop visible. [Exact results](docs/exact-results.md) · [Simulation results](docs/simulation-results.md)

<div align="center">
  <a href="docs/README.md#bankroll-over-10000-rounds"><img src="docs/images/bankroll-sessions.png" width="790" alt="Starting from 100 units, 88.84 percent of simulated sessions stopped by round 10,000"></a>
</div>

## Build and reproduce

Use CMake 3.22 or newer and a C++20 toolchain. Run from the repository root. The executable path below assumes a Windows multi-config generator.

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release -C Release --output-on-failure

$holdem = './out/release/casino-holdem/Release/casino_holdem.exe'
$policy = './out/casino-holdem-policy.bin'
& $holdem solve As Ks --flop Qs Js 2d
& $holdem exact --policy-out $policy
& $holdem simulate --policy-file $policy --rounds 10000 --seed 42
& $holdem report --policy-file $policy --seed 42 --output-dir out/casino-holdem-report
```

The report command repeats exact enumeration and runs the 10k, 1M and 10M comparisons, producing Markdown, JSON and CSV. With NumPy and Matplotlib installed, regenerate the PNGs from the exact export.

```powershell
python casino-holdem/docs/generate_charts.py out/casino-holdem-report/exact.json
```

[Implementation plan](docs/implementation-plan.md)
