#!/usr/bin/env python3
"""Verify one offline CPU preview per selected US V1.001 case against the pinned runtime."""

import argparse
import base64
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys

if __package__:
    from . import check_startup as check, compare_runs
else:
    import check_startup as check
    import compare_runs


REFERENCE = check.ROOT / "data/preview-us-v1.001.json"
TOOL = check.ROOT / "katana-recomp/tools/preview.py"
SUITES = {"startup": check.STARTUP, "arenas": check.arena_checks.ARENAS,
          "motion": check.motion.CASES, "all": check.CASES}


def load_tool():
    if not TOOL.is_file():
        raise ValueError("missing Katana preview tool, run git submodule update --init")
    spec = importlib.util.spec_from_file_location("katana_preview", TOOL)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def read_reference(path=REFERENCE):
    data = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=compare_runs.unique_object)
    if not isinstance(data, dict) or data.keys() != check.CASES.keys():
        raise ValueError("preview reference case list differs from the checker")
    for name, entry in data.items():
        expected = {"rgb_sha256", "metadata_sha256"}
        if name == "steer":
            expected.add("solo_summary_sha256")
        if (not isinstance(entry, dict) or entry.keys() != expected | {"request"} or
                type(entry["request"]) is not int or not 1 <= entry["request"] <= 0xffffffff or
                any(not isinstance(entry[k], str) or not re.fullmatch("[0-9a-f]{64}", entry[k])
                    for k in expected)):
            raise ValueError(f"malformed preview reference for {name}")
    return data


def verify(name, data, frame, reference, summaries, *, solo=False):
    # Only the last motion run includes comparisons with the other two.
    digest = compare_runs.digest
    expected = summaries[name]
    if name == "steer" and solo:
        expected = reference["solo_summary_sha256"]
    if digest(dict(case=name, **data)) != expected:
        raise ValueError("ordinary run summary changed with preview enabled")
    if frame["request"] > data["render_requests"] or frame["cycle"] > data["cycles"]:
        raise ValueError("capture outside the run")
    if reference["request"] != data["render_requests"]:
        raise ValueError("expected preview at the final render request")
    if frame["request"] != reference["request"]:
        return "custom"
    if frame["rgb_sha256"] != reference["rgb_sha256"]:
        raise ValueError(f"preview RGB differs, got {frame['rgb_sha256']}")
    if digest(frame) != reference["metadata_sha256"]:
        raise ValueError("preview counters or fingerprint differ")
    return "match"


def save_gallery(path, frames):
    """Embed only checked images and metrics. No scripts or assets are fetched."""
    template = Path(__file__).with_name("preview_gallery.html").read_text(encoding="utf-8")
    if not frames or template.count("__VERIFIED_FRAMES__") != 1:
        raise ValueError("missing frame data or invalid gallery template")
    payload = json.dumps(frames, separators=(",", ":"), ensure_ascii=True).replace("<", "\\u003c")
    page = template.replace("__VERIFIED_FRAMES__", payload)
    with path.open("x", encoding="utf-8", newline="\n") as stream:
        stream.write(page)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("runner", type=Path, help="trusted local trace executable built from this boot file")
    parser.add_argument("boot", type=Path, help="US V1.001 boot executable")
    parser.add_argument("tracks", type=Path, help="directory produced by dcdisc.py tracks")
    pick = parser.add_mutually_exclusive_group()
    pick.add_argument("--case", choices=check.CASES, help="one case, defaults to frames (Desert)")
    pick.add_argument("--suite", choices=SUITES, help="verify one request per case")
    parser.add_argument("--request", type=int, help="inspect an earlier 1-based request in a single case")
    parser.add_argument("--output", type=Path, help="save a single local PNG outside Git without overwriting")
    parser.add_argument("--gallery", type=Path, help="save a suite as a new offline .html file outside Git")
    parser.add_argument("--timeout", type=int, default=60, help="runner deadline in seconds per case")
    args = parser.parse_args(argv)
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    if args.gallery and not args.suite:
        parser.error("--gallery needs a suite such as --suite arenas")
    if args.suite and (args.output or args.request is not None):
        parser.error("--output and --request are for single cases only")
    if args.request is not None and not 1 <= args.request <= 0xffffffff:
        parser.error("--request must be a 1-based 32-bit number")
    name = "inputs"
    try:
        tool = load_tool()
        if args.output:
            tool.destination(args.output)
        gallery = tool.destination(args.gallery, ".html") if args.gallery else None
        frames = []
        reference = read_reference()
        summaries = json.loads(compare_runs.REFERENCE.read_text(encoding="utf-8"),
                               object_pairs_hook=compare_runs.unique_object)
        if not isinstance(summaries, dict) or summaries.keys() != check.CASES.keys():
            raise ValueError("ordinary run reference case list differs from the checker")
        cases = SUITES[args.suite] if args.suite else [args.case or "frames"]
        if args.request and args.request > reference[cases[0]]["request"]:
            raise ValueError("request past the end of this case")
        runner = args.runner.resolve(strict=True)
        boot = args.boot.resolve(strict=True)
        tracks = args.tracks.resolve(strict=True)
        check.verify_inputs(boot, tracks)
        files = (check.arena_checks.layout(tracks / "track15.iso")
                 if any(n in check.LOADED for n in cases) else None)
        paths = {}
        for name in cases:
            request = args.request or reference[name]["request"]
            data, log, stream = check.execute_case(
                name, runner, boot, tracks, args.timeout, queues=True, files=files, paths=paths,
                probes=True, preview_request=request)
            frame, pixels = tool.decode(log, stream, request)
            comparison = verify(name, data, frame, reference[name], summaries, solo=not args.suite)
            if args.output:
                tool.save(args.output, frame, pixels)
            row = dict(case=name, reference=comparison, **frame)
            if gallery:
                encoded = base64.b64encode(tool.png_bytes(frame, pixels)).decode("ascii")
                frames.append(dict(row, png=encoded))
            print(json.dumps(row, sort_keys=True), flush=True)
        if gallery:
            name = "gallery"
            save_gallery(gallery, frames)
    except (OSError, ValueError, subprocess.TimeoutExpired, OverflowError) as exc:
        print(f"{name} failed. {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
