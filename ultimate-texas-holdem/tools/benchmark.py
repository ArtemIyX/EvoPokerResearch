"""Measure one Release build's exact and seeded simulation workloads."""
import argparse
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import re
import struct
import subprocess
import threading
import time


class ProcessMemory(ctypes.Structure):
    _fields_ = [
        ("cb", wintypes.DWORD),
        ("page_fault_count", wintypes.DWORD),
        *[(name, ctypes.c_size_t) for name in (
            "peak_working_set", "working_set", "quota_peak_paged_pool", "quota_paged_pool",
            "quota_peak_nonpaged_pool", "quota_nonpaged_pool", "pagefile", "peak_pagefile",
        )],
    ]


def sample_peak(process, done, result):
    if not hasattr(ctypes, "WinDLL"):
        return
    query = ctypes.WinDLL("psapi.dll").GetProcessMemoryInfo
    query.argtypes = [wintypes.HANDLE, ctypes.POINTER(ProcessMemory), wintypes.DWORD]
    query.restype = wintypes.BOOL
    handle = int(process._handle)
    stats = ProcessMemory()
    stats.cb = ctypes.sizeof(stats)
    while True:
        if query(handle, ctypes.byref(stats), stats.cb):
            result["peak_working_set_bytes"] = max(
                stats.peak_working_set, result.get("peak_working_set_bytes", 0))
        if done.wait(0.02):
            break


def measure(exe, arguments, log):
    command = [str(exe), *map(str, arguments)]
    result = {"arguments": command}
    done = threading.Event()
    with log.open("w", encoding="utf-8") as file:
        start = time.perf_counter()
        with subprocess.Popen(command, stdout=file, stderr=subprocess.STDOUT) as process:
            monitor = threading.Thread(target=sample_peak, args=(process, done, result))
            monitor.start()
            try:
                status = process.wait()
                result["process_seconds"] = time.perf_counter() - start
            finally:
                done.set()
                monitor.join()
        if status != 0:
            raise RuntimeError(f"{command[1]} exited {status}. See {log}")
    output = log.read_text(encoding="utf-8")
    for label, field in (("Wall seconds", "exact_seconds"),
                         ("Simulation wall seconds", "simulation_seconds"),
                         ("Policy load seconds", "policy_load_seconds")):
        match = re.search(rf"^{label}: ([-.\deE+]+)", output, re.MULTILINE)
        if match:
            result[field] = float(match[1])
    return result


def checkpoint_body(path, ruleset, partition):
    prefix = b"uth-exact-checkpoint-v1\n" + ruleset.encode("ascii")
    data = path.read_bytes()
    if not data.startswith(prefix):
        raise ValueError(f"unexpected checkpoint header in {path}")
    config_size, actual_partition, size, _ = struct.unpack_from("<4Q", data, len(prefix))
    payload = data[len(prefix) + 32 + config_size:]
    if actual_partition != partition or len(payload) != size:
        raise ValueError(f"unexpected checkpoint partition or payload size in {path}")
    # Production writes the source revision above the policy row and aggregate.
    return payload.split(b"\n", 1)[1]


def verify_parity(before, after, repeats):
    before_exact, after_exact = before / "exact", after / "exact"
    for name in ("exact-summary.csv", "preflop.csv", "exact-payoffs.csv", "exact-outcomes.csv"):
        if (before_exact / name).read_bytes() != (after_exact / name).read_bytes():
            raise ValueError(f"exact result differs in {name}")
    meta = dict(line.split("=", 1) for line in (after_exact / "exact-metadata.txt").read_text().splitlines())
    partitions = int(meta["canonical_partitions"])
    for partition in range(partitions):
        path = Path("partitions") / f"{partition}.uth"
        if checkpoint_body(before_exact / path, meta["ruleset"], partition) != checkpoint_body(
                after_exact / path, meta["ruleset"], partition):
            raise ValueError(f"exact strategy or integer aggregate differs in partition {partition}")
    for repeat in range(1, repeats + 1):
        for count in (1, 1_000_000, 10_000_000):
            name = Path(f"runs-{repeat}") / f"simulation-{count}.json"
            old = json.loads((before / name).read_text(encoding="utf-8"))
            new = json.loads((after / name).read_text(encoding="utf-8"))
            for key in ("revision", "exact_configuration"):
                old.pop(key)
                new.pop(key)
            if old != new:
                raise ValueError(f"simulation differs in {name}")
    print(f"Parity verified for {partitions} exact checkpoint payloads, four exact CSVs, "
          f"and {3 * repeats} seeded simulation exports.", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--workers", type=int, default=16)
    parser.add_argument("--repeats", type=int, default=1)
    parser.add_argument("--compare-to", type=Path, help="baseline benchmark output directory")
    args = parser.parse_args()
    if args.repeats < 1:
        parser.error("--repeats must be at least one")
    exe = args.exe.resolve()
    output = args.output_dir.resolve()
    output.mkdir(parents=True, exist_ok=False)
    policy = output / "exact"
    benchmark = {}

    def run(name, arguments):
        result = measure(exe, arguments, output / f"{name}.log")
        benchmark[name] = result
        print(name, json.dumps(result, separators=(",", ":")), flush=True)

    run("exact-cold", ["exact", "--output-dir", policy, "--workers", args.workers])
    run("exact-resume", ["exact", "--output-dir", policy, "--workers", args.workers])
    run("preflop-AKs", ["solve", "--street", "preflop", "--hole", "As", "Ks",
                      "--exact-dir", policy])
    for repeat in range(1, args.repeats + 1):
        for count in (1, 1_000_000, 10_000_000):
            run(f"simulate-{count}-{repeat}", [
                "simulate", "--policy-dir", policy, "--seed", 42, "--rounds", count,
                "--workers", args.workers, "--output-dir", output / f"runs-{repeat}"])
    (output / "benchmark.json").write_text(json.dumps(benchmark, indent=2) + "\n", encoding="utf-8")
    if args.compare_to is not None:
        verify_parity(args.compare_to, output, args.repeats)


if __name__ == "__main__":
    main()
