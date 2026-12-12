#!/usr/bin/env python3
"""Run deterministic headless checks against a local US V1.001 build and tracks."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
WATCH = "8c061640,8c060ec0,8c05fec0,8c06a340,8c061c80,8c069020,8c068820,8c0668a0,8c05d440,8c01555c,8c0d0ce6"
START = "90:0008,96:0000,300:0008,306:0000"
LEFT = START + ",420:0040,426:0000,480:0004,486:0000"
CONFIRM = LEFT + "".join(f",{frame}:0004,{frame + 10}:0000" for frame in range(1000, 3000, 375))
CASES = {
    "logos": (6_000_000_000, ""),
    "retry": (2_600_000_000, START + ",480:0004,486:0000"),
    "shell": (10_500_000_000, LEFT),
    "select": (10_500_000_000, CONFIRM),
}
DATA_TRACKS = {
    "track01.iso": "b5f4ef317f89b02c35a3e9616a8664e5be3dff5f855e7aa77fc3629c69ae3965",
    "track03.iso": "5e57efcdb549cf09ae3c2f6b5af1cb78d8f7056a30f67eb6e2f6c8458e287be4",
    "track15.iso": "069fd840d23b35c89322d2027f781d2ecf141a5edd922ec878643c479142dd52",
}


def verify_hash(path, expected):
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    if digest.hexdigest() != expected:
        raise ValueError(f"{path.name} does not match the tested US V1.001 input")


def observations(case, log):
    target, script = CASES[case]
    stop = re.search(r"cycle target at virtual cycle (\d+) \(frame (\d+)\)", log)
    metrics = re.search(r"yuv_textures=(\d+) ta_blocks=(\d+) render_requests=(\d+)", log)
    if not stop or int(stop[1]) < target or not metrics:
        raise ValueError("missing device counters or cycle target")
    yuv, blocks, renders = map(int, metrics.groups())
    hits = {pc: int(count) for pc, count in re.findall(r"watch ([0-9a-f]{8}) hits=(\d+)", log)}
    if set(hits) != set(WATCH.split(",")):
        raise ValueError("watch set differs from the requested one")
    presses = re.findall(r"Maple frame (\d+) sampled script entry (\d+) \(0x([0-9A-F]+)\)", log)
    expected = [change.split(":") for change in script.split(",") if change]
    samples = [(frame, str(index), mask) for index, (frame, mask) in enumerate(expected, 1)]
    if presses != samples:
        raise ValueError("the controller did not sample the expected button changes")
    reads = [(int(a), int(n)) for a, n in re.findall(r"gdrom: dma fad (\d+) count (\d+)", log)]

    def covers(first, sectors):
        end = first
        for fad, count in sorted(reads):
            if fad <= end:
                end = max(end, fad + count)
        return end >= first + sectors

    if not blocks or not renders or not yuv or not hits["8c0d0ce6"] or hits["8c01555c"]:
        raise ValueError("expected movie, cursor and graphics activity without a decoder error")
    if "gdrom read failed" in log or "unresolved jump" in log:
        raise ValueError("disc read or branch resolution failed")
    if case == "logos":
        # LBA + 150, sector count rounded up from the manifest.
        if yuv < 800 or not all(covers(f, n) for f, n in ((532002, 2308), (378074, 3335), (381409, 1489))):
            raise ValueError("incomplete logo reads or too few YUV conversions")
    else:
        scans = 2 if case == "retry" else 1
        if (hits["8c061640"], hits["8c060ec0"], hits["8c05fec0"]) != (1, 8 * scans, scans):
            raise ValueError("unexpected title or memory-unit prompt path")
        if case == "retry":
            if hits["8c06a340"] or hits["8c061c80"]:
                raise ValueError("retry unexpectedly entered the shell")
        else:
            if hits["8c06a340"] != 1 or not covers(376031, 2010):
                raise ValueError("missing shell entry or incomplete shell container")
            screens = tuple(bool(hits[pc]) for pc in ("8c069020", "8c068820", "8c0668a0"))
            if case == "shell" and (hits["8c061c80"] != 1 or screens != (True, False, False)):
                raise ValueError("unexpected shell transition without further input")
            if case == "select" and (hits["8c061c80"] < 3 or not all(screens) or not covers(384294, 1)):
                raise ValueError("selection stream was not reached")
    return dict(cycles=int(stop[1]), frame=int(stop[2]), yuv=yuv, ta_blocks=blocks,
                render_requests=renders, dma_reads=len(reads), hits=hits)


def run_case(case, runner, boot, tracks, timeout):
    target, script = CASES[case]
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    env.update(KR_DISC=str(tracks), KR_TIMEOUT=str(timeout), KR_ABORT_ON_MENU="1",
               KR_CYCLES=str(target), KR_WATCH=WATCH, KR_LOG_GDROM="1")
    if script:
        env["KR_MAPLE_SCRIPT"] = script
    with tempfile.TemporaryDirectory(prefix="swd-test-") as tmp:
        result = subprocess.run([runner, boot], env=env, cwd=tmp, timeout=timeout + 10,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log = result.stdout.decode("utf-8", errors="replace")
    if result.returncode:
        detail = [line for line in log.splitlines() if line.startswith("katana-recomp:")
                  and "watch " not in line]
        raise ValueError(f"runner exited {result.returncode}. " + " ".join(detail[-5:]))
    return observations(case, log)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runner", type=Path, help="trusted local Katana trace executable built from this boot file")
    parser.add_argument("boot", type=Path, help="local US V1.001 boot executable")
    parser.add_argument("tracks", type=Path, help="track directory produced by dcdisc.py tracks")
    parser.add_argument("--case", choices=CASES, help="run one case instead of all four")
    parser.add_argument("--timeout", type=int, default=60, help="diagnostic seconds per case (default 60)")
    args = parser.parse_args()
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    case = "inputs"
    try:
        boot = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"][0]["boot_file"]
        verify_hash(args.boot, boot["sha256"])
        for name, sha in DATA_TRACKS.items():
            verify_hash(args.tracks / name, sha)
        for case in ([args.case] if args.case else CASES):
            data = run_case(case, args.runner.resolve(strict=True), args.boot.resolve(),
                            args.tracks.resolve(), args.timeout)
            print(json.dumps(dict(case=case, **data), sort_keys=True), flush=True)
    except (OSError, ValueError, subprocess.TimeoutExpired) as exc:
        print(f"{case} failed. {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
