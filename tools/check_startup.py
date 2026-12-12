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
WATCH = ("8c061640,8c060ec0,8c05fec0,8c06a340,8c061c80,8c069020,8c068820,8c0668a0,8c05d440,8c01555c,8c0d0ce6,"
         "8c0d35a4,8c0d7b60,8c0d7330,8c0d2098,8c0543e0,8c05bd20,8c04ee40,8c078900,8c075e40")
START = "90:0008,96:0000,300:0008,306:0000"
LEFT = START + ",420:0040,426:0000,480:0004,486:0000"
CONFIRM = LEFT + "".join(f",{frame}:0004,{frame + 10}:0000" for frame in range(1000, 3000, 375))
CASES = {
    "logos": (6_000_000_000, ""),
    "retry": (2_600_000_000, START + ",480:0004,486:0000"),
    "shell": (10_500_000_000, LEFT),
    "select": (10_500_000_000, CONFIRM),
    "desert": (15_500_000_000, CONFIRM),
    "frames": (15_500_000_000, CONFIRM + ",3850:0004,3860:0000"),
}
DATA_TRACKS = {
    "track01.iso": "b5f4ef317f89b02c35a3e9616a8664e5be3dff5f855e7aa77fc3629c69ae3965",
    "track03.iso": "5e57efcdb549cf09ae3c2f6b5af1cb78d8f7056a30f67eb6e2f6c8458e287be4",
    "track15.iso": "069fd840d23b35c89322d2027f781d2ecf141a5edd922ec878643c479142dd52",
}


# Require the same FAD mapping and file names used by the reference runs.
EXPECTED_TOC = """1 data 0 756 track01.iso
2 audio 756 44244 -
3 data 45000 164763 track03.iso
4 audio 209763 10576 -
5 audio 220339 17148 -
6 audio 237487 14759 -
7 audio 252246 13372 -
8 audio 265618 15276 -
9 audio 280894 18635 -
10 audio 299529 18051 -
11 audio 317580 16524 -
12 audio 334104 15321 -
13 audio 349425 12743 -
14 audio 362168 13311 -
15 data 375479 173671 track15.iso""".splitlines()


def verify_toc(path):
    lines = path.read_text(encoding="ascii").split("\n")
    if any(len(line) > 500 or "\0" in line for line in lines):
        raise ValueError("invalid disc.toc line")
    records = [" ".join(line.split()) for line in lines
               if line.strip() and not line.startswith("#")]
    if records != EXPECTED_TOC:
        raise ValueError("disc.toc differs from the US V1.001 track layout")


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
    watches = re.findall(r"watch ([0-9a-f]{8}) hits=(\d+) first=(\d+) last=(\d+) "
                         r"first_pr=([0-9a-f]{8}) last_pr=([0-9a-f]{8})", log)
    hits = {pc: int(count) for pc, count, *_ in watches}
    if len(watches) != len(hits) or set(hits) != set(WATCH.split(",")):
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
            if case in ("select", "desert", "frames") and (
                    hits["8c061c80"] < 3 or not all(screens) or not covers(384294, 15)):
                raise ValueError("incomplete shell path or selection stream")
    if case in ("select", "desert", "frames"):
        events = tuple(hits[pc] for pc in ("8c0d35a4", "8c0d7b60", "8c0d7330", "8c0d2098"))
        if events != (15, 15, 15, 16):
            raise ValueError("unexpected audio interrupt, callback or rearm count")
    if case in ("desert", "frames"):
        if not covers(540414, 1165) or not covers(531565, 17):
            raise ValueError("incomplete Desert or game font reads")
        trace = {pc: (int(first), int(last), start, end) for pc, _, first, last, start, end in watches}
        gate, frame, pairs = (hits[pc] for pc in ("8c05bd20", "8c04ee40", "8c078900"))
        if case == "desert":
            if gate or frame or pairs or hits["8c075e40"] or trace["8c0543e0"][3] != "8c050efc":
                raise ValueError("expected to wait for input after loading")
        else:
            if gate != 1 or frame < 700 or abs(frame - pairs) > 1 or hits["8c075e40"] < pairs:
                raise ValueError("missing repeated frame or object-pair passes")
            if (trace["8c05bd20"][2] != "8c05107e" or
                    trace["8c04ee40"][2:] != ("8c051096", "8c051096") or
                    not trace["8c0543e0"][1] < trace["8c05bd20"][0] < trace["8c04ee40"][0]):
                raise ValueError("unexpected caller or ordering at the post-load input gate")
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
    parser.add_argument("--case", choices=CASES, help="run one case instead of all cases")
    parser.add_argument("--timeout", type=int, default=60, help="diagnostic seconds per case (default 60)")
    args = parser.parse_args()
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    case = "inputs"
    try:
        boot = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"][0]["boot_file"]
        verify_hash(args.boot, boot["sha256"])
        verify_toc(args.tracks / "disc.toc")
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
