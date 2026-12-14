#!/usr/bin/env python3
"""Profile the library boundary at run time: which library functions the game's own code
really calls, what it hands them, where the table stubs lead, and which devices each
call ends up touching. The static list in data/library-boundary-us-v1.001.tsv cannot
see through stubs and function pointers; this can.

    python -B tools/profile_boundary.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks ../dc-work/profile

The runner is a Katana trace build of this boot file. The output directory must be new
or empty and outside the checkout: it receives one log per case and the merged
boundary-profile.tsv. Each case is one of the scripted runs of check_startup.py with
KR_BOUNDARY set to the game's code range. Nothing here changes what the game does.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import subprocess
import sys
import tempfile

if __package__:
    from . import check_startup as check
else:
    import check_startup as check

GAME = "8c04d740:8c0c13d0"          # the game's own code; libraries lie on both sides
MERGE = check.ROOT / "katana-recomp/tools/boundary_profile.py"
NAMES = check.ROOT / "symbols/swd_us_v1.001.csv"
STATIC = check.ROOT / "data/library-boundary-us-v1.001.tsv"


def outside_checkout(path: Path) -> Path:
    resolved = path.resolve()
    for parent in (resolved, *resolved.parents):
        if parent == check.ROOT or (parent / ".git").exists():
            raise ValueError(f"choose an output directory outside Git checkouts ({parent})")
    return resolved


def environment(case: str, tracks: Path, timeout: int) -> dict:
    target, script = check.CASES[case]
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    env.update(KR_DISC=str(tracks), KR_TIMEOUT=str(timeout), KR_ABORT_ON_MENU="1",
               KR_CYCLES=str(target), KR_BOUNDARY=GAME)
    if script:
        env["KR_MAPLE_SCRIPT"] = script
    return env


def run_case(case: str, runner: Path, boot: Path, tracks: Path, out: Path, timeout: int) -> Path:
    log = out / f"{case}.log"
    with tempfile.TemporaryDirectory(prefix="swd-profile-") as tmp:
        result = subprocess.run([runner, boot], env=environment(case, tracks, timeout), cwd=tmp,
                                timeout=timeout + 10, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log.write_bytes(result.stdout)
    if result.returncode:
        raise ValueError(f"{case}: the runner stopped with status {result.returncode}; see {log}")
    if b"katana-recomp: boundary range=" not in result.stdout:
        raise ValueError(f"{case}: no profile in the log. Is the runner a trace build of Katana with kr_boundary.c?")
    return log


def main() -> int:
    parser = argparse.ArgumentParser(description="Profile the game's calls into its libraries over the scripted cases.")
    parser.add_argument("runner", type=Path, help="trusted local Katana trace executable built from this boot file")
    parser.add_argument("boot", type=Path, help="local US V1.001 boot executable")
    parser.add_argument("tracks", type=Path, help="track directory produced by dcdisc.py tracks")
    parser.add_argument("out", type=Path, help="new or empty directory outside the checkout")
    parser.add_argument("--case", action="append", choices=check.CASES, help="profile only this case (repeatable)")
    parser.add_argument("--timeout", type=int, default=120, help="seconds per case (default 120)")
    parser.add_argument("--jobs", type=int, default=2, help="cases to run at once (default 2)")
    args = parser.parse_args()
    try:
        if args.timeout < 1 or args.jobs < 1:
            raise ValueError("--timeout and --jobs must be positive")
        out = outside_checkout(args.out)
        out.mkdir(parents=True, exist_ok=True)
        if any(out.iterdir()):
            raise ValueError(f"{out} is not empty")
        check.verify_inputs(args.boot, args.tracks)
        runner, boot, tracks = args.runner.resolve(strict=True), args.boot.resolve(), args.tracks.resolve()
        cases = args.case or list(check.CASES)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            logs = list(pool.map(lambda case: run_case(case, runner, boot, tracks, out, args.timeout), cases))
        merged = out / "boundary-profile.tsv"
        command = [sys.executable, "-I", "-B", str(MERGE), *map(str, logs), "--names", str(NAMES),
                   "--static", str(STATIC), "--tsv", str(merged)]
        summary = subprocess.run(command, capture_output=True, text=True, timeout=120)
        if summary.returncode:
            raise ValueError(summary.stderr.strip() or "the merge failed")
    except (OSError, ValueError, subprocess.TimeoutExpired) as exc:
        print(f"profile_boundary: {exc}", file=sys.stderr)
        return 1
    print(f"{len(cases)} case(s): {', '.join(cases)}")
    print(summary.stdout, end="")
    print(f"Wrote {merged}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
