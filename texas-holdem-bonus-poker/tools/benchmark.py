"""Measure and compare Phase 4 and optimized Release binaries."""
import argparse
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import platform
import statistics
import subprocess
import time


class ProcessMemory(ctypes.Structure):
    _fields_ = [
        ("cb", wintypes.DWORD),
        ("PageFaultCount", wintypes.DWORD),
        ("PeakWorkingSetSize", ctypes.c_size_t),
        ("WorkingSetSize", ctypes.c_size_t),
        ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
        ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
        ("PagefileUsage", ctypes.c_size_t),
        ("PeakPagefileUsage", ctypes.c_size_t),
    ]


def windows_peak_mib(process):
    if platform.system() != "Windows":
        return None
    get_memory = ctypes.WinDLL("psapi", use_last_error=True).GetProcessMemoryInfo
    get_memory.argtypes = [wintypes.HANDLE, ctypes.POINTER(ProcessMemory), wintypes.DWORD]
    get_memory.restype = wintypes.BOOL
    memory = ProcessMemory()
    memory.cb = ctypes.sizeof(memory)
    # Popen retains the original Windows handle after communicate() waits.
    if not get_memory(int(process._handle), ctypes.byref(memory), memory.cb):
        return None
    return memory.PeakWorkingSetSize / (1024 * 1024)


def run(binary, *args):
    start = time.perf_counter()
    with subprocess.Popen([binary, *map(str, args)], stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True) as process:
        stdout, stderr = process.communicate()
        elapsed = time.perf_counter() - start
        peak_mib = windows_peak_mib(process)
    if process.returncode:
        raise RuntimeError(f"{binary} {args} failed: {stderr}")
    return elapsed, peak_mib, stdout


def record(rows, name, measurement):
    elapsed, peak_mib, stdout = measurement
    times = dict(field.split("=", 1) for field in stdout.split() if "=" in field)
    rows.setdefault(name, []).append({
        "wall_seconds": elapsed,
        "working_set_mib": peak_mib,
        "solver_seconds": float(times["seconds"]) if "seconds" in times else None,
    })
    return stdout


def semantic_json(path):
    data = json.loads(path.read_text(encoding="utf-8"))
    data.pop("seconds")
    data.pop("load_seconds", None)
    if "stream" in data:
        for variants in data["policies"].values():
            for row in variants.values():
                # Phase 4 exports the resulting paired CI without its raw second moment.
                row.pop("paired_net_squared", None)
    return data


def summarize(rows):
    summary = {}
    for label, runs in rows.items():
        summary[label] = {}
        for key in runs[0]:
            values = [run[key] for run in runs if run[key] is not None]
            summary[label][key] = statistics.median(values) if values else None
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--workers", type=int, default=8)
    parser.add_argument("--repeats", type=int, default=3)
    options = parser.parse_args()
    if options.repeats < 1:
        parser.error("--repeats must be positive")

    output = options.output.resolve()
    rows = {}
    turn = ("turn", "As", "Ad", "2c", "3c", "4c", "5c")
    flop = ("flop", *turn[1:-1])
    for repetition in range(options.repeats):
        dirs = {}
        transcripts = {}
        for label, binary in (("before", options.before.resolve()), ("after", options.after.resolve())):
            path = output / f"{label}-{repetition}"
            dirs[label] = path
            transcripts[label] = [
                record(rows, f"{label}-turn", run(binary, *turn)),
                record(rows, f"{label}-flop", run(binary, *flop)),
            ]
            record(rows, f"{label}-exact", run(binary, "exact", options.workers, path / "exact"))
            record(rows, f"{label}-10M", run(binary, "simulate", path / "exact/policy.bin", 10_000_000,
                                              42, path / "10M"))
        before, after = dirs["before"], dirs["after"]
        if transcripts["before"] != transcripts["after"]:
            raise ValueError("turn or flop result changed")
        for file in ("hands.csv", "policy.bin"):
            if (before / "exact" / file).read_bytes() != (after / "exact" / file).read_bytes():
                raise ValueError(f"{file} changed")
        for file in ("exact/exact.json", "10M/simulation.json"):
            if semantic_json(before / file) != semantic_json(after / file):
                raise ValueError(f"{file} counts or estimates changed")

    result = {"platform": platform.platform(), "processor": platform.processor(),
              "workers": options.workers, "repeats": options.repeats,
              "parity": True, "median": summarize(rows), "measurements": rows}
    (output / "benchmark.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result["median"], indent=2))


if __name__ == "__main__":
    main()
