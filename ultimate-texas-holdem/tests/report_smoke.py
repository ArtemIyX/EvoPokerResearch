"""Regenerate the report from verified fixtures and reject inconsistent inputs."""
import csv
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def command(args, success=True):
    run = subprocess.run(args, capture_output=True, text=True, encoding="utf-8", timeout=40)
    if (run.returncode == 0) != success:
        raise RuntimeError(f"Unexpected exit {run.returncode}: {args}\n{run.stdout}{run.stderr}")
    return run


def corrupt_simulation(source, target, variant):
    target.mkdir()
    original = source / "simulation-10000"
    destination = target / original.name
    sample = json.loads(original.with_suffix(".json").read_text(encoding="utf-8"))
    with original.with_suffix(".csv").open(newline="", encoding="utf-8") as file:
        csv_rows = list(csv.DictReader(file))
    if variant == "metric":
        row = next(item for item in csv_rows
                   if item["scope"] == "optimal" and item["metric"] == "net_half_ante")
        row["value"] = str(int(row["value"]) + 1)
    elif variant == "fingerprint":
        sample["exact_configuration"] += "-mismatch"
        for row in csv_rows:
            row["exact_configuration"] = sample["exact_configuration"]
    elif variant == "schema":
        sample["schema"] = 999
        for row in csv_rows:
            row["schema"] = "999"
    destination.with_suffix(".json").write_text(json.dumps(sample), encoding="utf-8")
    with destination.with_suffix(".csv").open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=csv_rows[0].keys())
        writer.writeheader()
        writer.writerows(csv_rows)


def verify_corruption_rejected(render, exact):
    sys.path.insert(0, str(render.parent))
    from report_inputs import ReportInputError, verify_checkpoint

    metadata = dict(line.split("=", 1) for line in (exact / "exact-metadata.txt").read_text(
        encoding="utf-8").splitlines())
    path = exact / "partitions" / "0.uth"
    damaged = bytearray(path.read_bytes())
    verify_checkpoint(bytes(damaged), metadata["configuration"], 0, path)
    damaged[-1] ^= 1
    try:
        verify_checkpoint(bytes(damaged), metadata["configuration"], 0, path)
    except ReportInputError as error:
        assert "checkpoint checksum mismatch" in str(error)
    else:
        raise AssertionError("A length-preserving checkpoint mutation was accepted")


def main():
    cli, render, exact, simulation, output = map(Path, sys.argv[1:])
    verify_corruption_rejected(render, exact)
    command([str(cli), "frequencies", "--output-dir", str(exact)])
    with (exact / "exact-hand-frequencies.csv").open(newline="", encoding="utf-8") as file:
        frequencies = {row["rank"]: int(row["count"]) for row in csv.DictReader(file)}
    assert len(frequencies) == 10 and sum(frequencies.values()) == 133_784_560
    assert frequencies["royal_flush"] == 4_324

    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        staging = Path(temp)
        report = staging / "report.md"
        base = [sys.executable, "-B", str(render), "--exact-dir", str(exact),
                "--rounds", "10000", "--output", str(report)]
        good = [*base, "--simulation-dir", str(simulation)]
        command(good)
        first = report.read_bytes()
        markdown = first.decode("utf-8")
        for marker in ("27,813,810,024,000", "133,784,560", "AKs", "AKo", "K2s", "10,000"):
            assert marker in markdown, marker
        command([*good, "--check"])
        assert report.read_bytes() == first
        report.write_bytes(first + b"\nStale report")
        stale = command([*good, "--check"], success=False)
        assert "stale Markdown report" in stale.stderr
        report.write_bytes(first)

        for variant in ("metric", "fingerprint", "schema"):
            bad = staging / variant
            corrupt_simulation(simulation, bad, variant)
            command([*base, "--simulation-dir", str(bad)], success=False)
            assert report.read_bytes() == first
    print("Report regeneration, provenance and JSON/CSV rejection verified.")


if __name__ == "__main__":
    main()
