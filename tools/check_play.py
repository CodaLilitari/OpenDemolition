#!/usr/bin/env python3
"""Compare frames drawn on the GPU by a play build with the verified CPU preview.

For each case the trace runner renders the reference request on the CPU (checked against
the pinned digests as in check_preview.py), and the play build runs the same controller
script and saves the frame it drew for the same render request. The two images are
compared pixel by pixel. Images stay in memory or in a temporary directory.

Needs a display for the play build. On Linux without one, xvfb-run is used when it is
installed (Mesa's software renderer is enough, at roughly a minute per case).
"""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

if __package__:
    from . import check_preview, check_startup as check, compare_runs
else:
    import check_preview
    import check_startup as check
    import compare_runs

TOLERANCE = 8        # per channel, out of 255
REQUIRED = 0.98      # share of pixels within the tolerance


def read_ppm(path):
    magic, size, _, pixels = path.read_bytes().split(b"\n", 3)
    width, height = map(int, size.split())
    if magic != b"P6" or len(pixels) != width * height * 3:
        raise ValueError("malformed frame from the play build")
    return width, height, pixels


def compare(expected, actual):
    """Shares of identical pixels and of pixels within TOLERANCE, and the count beyond it."""
    identical = close = 0
    for i in range(0, len(expected), 3):
        d = max(abs(expected[i] - actual[i]), abs(expected[i + 1] - actual[i + 1]),
                abs(expected[i + 2] - actual[i + 2]))
        identical += d == 0
        close += d <= TOLERANCE
    pixels = len(expected) // 3
    return identical / pixels, close / pixels, pixels - close


def display_wrapper():
    if os.name == "nt" or sys.platform == "darwin" or os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        return []
    if not shutil.which("xvfb-run"):
        raise ValueError("no display and no xvfb-run")
    return ["xvfb-run", "-a", "-s", "-screen 0 1280x960x24"]


def gpu_frame(play, boot, tracks, name, request, timeout, wrapper):
    _, script = check.CASES[name]
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    if script:
        env["KR_MAPLE_SCRIPT"] = script
    with tempfile.TemporaryDirectory(prefix="swd-play-") as tmp:
        frame = Path(tmp) / "frame.ppm"
        result = subprocess.run([*wrapper, play, boot, "--disc", tracks, "--scale", "1", "--unthrottled",
                                 "--shot", f"{request}={frame}"],
                                cwd=tmp, env=env, capture_output=True, text=True, timeout=timeout)
        if result.returncode or not frame.is_file():
            tail = " ".join(result.stderr.splitlines()[-2:])
            raise ValueError(f"play build exited {result.returncode}. {tail}")
        return read_ppm(frame)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("play", type=Path, help="kr_play built from this boot file (katana-recomp/tools/play.py)")
    parser.add_argument("runner", type=Path, help="trace executable built from this boot file (headless.py)")
    parser.add_argument("boot", type=Path, help="US V1.001 boot executable")
    parser.add_argument("tracks", type=Path, help="directory produced by dcdisc.py tracks")
    pick = parser.add_mutually_exclusive_group()
    pick.add_argument("--case", choices=check.CASES, help="one case, defaults to frames (Desert)")
    pick.add_argument("--suite", choices=check_preview.SUITES, help="one request per case")
    parser.add_argument("--timeout", type=int, default=60, help="trace runner deadline in seconds per case")
    parser.add_argument("--play-timeout", type=int, default=600, help="play build deadline in seconds per case")
    args = parser.parse_args(argv)
    name = "inputs"
    failed = 0
    try:
        tool = check_preview.load_tool()
        reference = check_preview.read_reference()
        summaries = json.loads(compare_runs.REFERENCE.read_text(encoding="utf-8"),
                               object_pairs_hook=compare_runs.unique_object)
        cases = check_preview.SUITES[args.suite] if args.suite else [args.case or "frames"]
        play, runner = args.play.resolve(strict=True), args.runner.resolve(strict=True)
        boot, tracks = args.boot.resolve(strict=True), args.tracks.resolve(strict=True)
        check.verify_inputs(boot, tracks)
        wrapper = display_wrapper()
        files = (check.arena_checks.layout(tracks / "track15.iso")
                 if any(n in check.LOADED for n in cases) else None)
        paths = {}
        for name in cases:
            request = reference[name]["request"]
            data, log, stream = check.execute_case(
                name, runner, boot, tracks, args.timeout, queues=True, files=files, paths=paths,
                probes=True, preview_request=request)
            frame, pixels = tool.decode(log, stream, request)
            if check_preview.verify(name, data, frame, reference[name], summaries, solo=not args.suite) != "match":
                raise ValueError("CPU preview differs from the reference")
            width, height, drawn = gpu_frame(play, boot, tracks, name, request, args.play_timeout, wrapper)
            if (width, height) != (frame["width"], frame["height"]):
                raise ValueError(f"frame sizes differ: CPU {frame['width']}x{frame['height']}, GPU {width}x{height}")
            identical, close, beyond = compare(pixels, drawn)
            ok = close >= REQUIRED
            failed += not ok
            print(json.dumps(dict(case=name, request=request, identical=round(identical, 4),
                                  within_tolerance=round(close, 4), beyond_tolerance=beyond,
                                  result="match" if ok else "differs"), sort_keys=True), flush=True)
    except (OSError, ValueError, subprocess.TimeoutExpired, OverflowError) as exc:
        print(f"{name} failed. {exc}", file=sys.stderr)
        return 1
    if failed:
        print(f"{failed} of {len(cases)} cases have fewer than {REQUIRED:.0%} of pixels within "
              f"{TOLERANCE}/255 of the CPU preview", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
