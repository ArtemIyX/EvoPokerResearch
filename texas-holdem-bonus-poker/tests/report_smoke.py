"""Regenerate the report from CTest fixtures and cross-check published results."""
import csv
import json
from pathlib import Path
import subprocess
import sys


def load(path):
    data = json.loads(path.read_text(encoding="utf-8"))
    data.pop("seconds")
    data.pop("load_seconds", None)
    return data


def main():
    source, qa = map(Path, sys.argv[1:])
    report = qa / "report"
    command = [
        sys.executable, "-B", source / "tools/generate_report.py",
        "--exact", qa / "exact/exact.json", "--hands", qa / "exact/hands.csv",
        "--simulation", qa / "smoke/simulation.json", "--output", report,
    ]
    subprocess.run(command, check=True)
    for name in ("exact.json", "simulation-10000.json"):
        assert load(report / "data" / name) == load(source / "docs/data" / name), name
    assert (report / "data/hands.csv").read_text(encoding="utf-8") == (
        source / "docs/data/hands.csv").read_text(encoding="utf-8")
    with (report / "data/policies.csv").open(newline="", encoding="utf-8") as file:
        rows = list(csv.DictReader(file))
    assert len(rows) == 16
    row = next(item for item in rows if item["source"] == "exact" and item["policy"] == "optimal")
    assert float(row["ante_edge"]) == 1_133_091_156_680 / 55_627_620_048_000
    for name in (source / "docs/data", report / "data"):
        assert (name / "hand-frequencies.csv").stat().st_size > 0
    assert "55,627,620,048,000" in (report / "report.md").read_text(encoding="utf-8")

    corrupt = qa / "bad-simulation.json"
    changed = json.loads((qa / "smoke/simulation.json").read_text(encoding="utf-8"))
    changed["policies"]["optimal"]["reoptimized"]["totals"]["wager_nets"][0] += 1
    corrupt.write_text(json.dumps(changed), encoding="utf-8")
    command[command.index("--simulation") + 1] = corrupt
    bad_run = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    assert bad_run.returncode != 0 and "Profit reconciliation failed" in bad_run.stderr


if __name__ == "__main__":
    main()
