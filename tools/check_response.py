#!/usr/bin/env python3
"""Match Desert input changes to position samples and offline previews in three runs."""

import argparse
from bisect import bisect_right
import json
import math
from pathlib import Path
import subprocess
import sys

if __package__:
    from . import check_preview as preview, check_startup as check, compare_runs
else:
    import check_preview as preview
    import check_startup as check
    import compare_runs


# Consecutive requests around the press, a sustained hold, both sides of
# the release, and the final request. These are not controller frame IDs.
REQUESTS = (*range(3135, 3147), 3444, 3485, 3486, 3785)
CASES = check.motion.CASES
PAIRS = (("frames", "drive"), ("frames", "steer"), ("drive", "steer"))
REFERENCE = check.ROOT / "data/response-us-v1.001.json"


def scheduled_mask(case, cycle):
    """Mask on the script clock. The startup checker verifies the actual Maple trace."""
    frame = cycle // check.FRAME_CYCLES
    value = "0000"
    for change in check.CASES[case][1].split(","):
        start, mask = change.split(":")
        if int(start) > frame:
            break
        value = mask
    return value


def observation(case, fields, points):
    """Locate the latest position visit no later than this request in this run."""
    cycle = fields["cycle"]
    visit = bisect_right([point[0] for point in points], cycle)
    if visit == 0:
        raise ValueError("request precedes the first position visit")
    return dict(cycle=cycle, frame=cycle // check.FRAME_CYCLES, scheduled_mask=scheduled_mask(case, cycle),
                visit=visit, sample_cycle=points[visit - 1][0],
                next_cycle=points[visit][0] if visit < len(points) else None,
                rgb_sha256=fields["rgb_sha256"], capture_sha256=compare_runs.digest(fields))


def changed_pixels(a, b):
    if len(a) != len(b) or len(a) % 3:
        raise ValueError("incompatible RGB buffers")
    if a == b:
        return 0
    return sum(a[i:i+3] != b[i:i+3] for i in range(0, len(a), 3))


def compare(request, images, paths):
    records = {}
    for case in CASES:
        fields, rgb = images[case]
        if (fields["request"] != request or (fields["width"], fields["height"]) != (640, 480)
                or len(rgb) != 640 * 480 * 3):
            raise ValueError(f"unexpected capture for {case} request {request}")
        records[case] = observation(case, fields, paths[case])
    aligned = {(r["frame"], r["visit"]) for r in records.values()}
    if len(aligned) != 1:
        raise ValueError(f"request {request} spans different frames or visits")
    frame, visit = aligned.pop()
    pairs = {}
    for left, right in PAIRS:
        a, b = (paths[k][visit - 1] for k in (left, right))
        pairs[f"{left}_{right}"] = dict(
            pixels=changed_pixels(images[left][1], images[right][1]), words_differ=a[2] != b[2],
            vehicle=round(math.dist(a[1][:3], b[1][:3]), 6),
            camera=round(math.dist(a[1][3:], b[1][3:]), 6))
    return dict(request=request, frame=frame, visit=visit, cases=records, pairs=pairs)


def measure(runner, boot, tracks, timeout):
    tool = preview.load_tool()
    if not hasattr(tool, "decode_many"):
        raise ValueError("update the Katana submodule and rebuild the runner for batch previews")
    refs = preview.read_reference()
    summaries = json.loads(compare_runs.REFERENCE.read_text(encoding="utf-8"),
                           object_pairs_hook=compare_runs.unique_object)
    if not isinstance(summaries, dict) or summaries.keys() != check.CASES.keys():
        raise ValueError("unexpected set of run summaries")
    check.verify_inputs(boot, tracks)
    files = check.arena_checks.layout(tracks / "track15.iso")
    paths, batches = {}, {}
    for case in CASES:
        data, log, payload = check.execute_case(
            case, runner, boot, tracks, timeout, queues=True, files=files, paths=paths,
            probes=True, preview_request=",".join(map(str, REQUESTS)))
        batch = tool.decode_many(log, payload, REQUESTS)
        for fields, _ in batch:
            preview.verify(case, data, fields, refs[case], summaries)
        batches[case] = batch
    return [compare(req, {case: batches[case][i] for case in CASES}, paths)
            for i, req in enumerate(REQUESTS)]


def verify(rows, reference):
    if (not isinstance(reference, dict) or set(reference) != {str(r) for r in REQUESTS}
            or [row["request"] for row in rows] != list(REQUESTS)):
        raise ValueError("unexpected response request list")
    for row in rows:
        key = str(row["request"])
        actual = compare_runs.digest(row)
        if actual != reference[key]:
            raise ValueError(f"response differs at request {key}, got {actual}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("runner", type=Path, help="trusted local trace executable for this boot file")
    parser.add_argument("boot", type=Path)
    parser.add_argument("tracks", type=Path)
    parser.add_argument("--timeout", type=int, default=90, help="runner deadline per case in seconds")
    parser.add_argument("--json", action="store_true", help="print complete JSON Lines instead of the pixel table")
    args = parser.parse_args(argv)
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    try:
        reference = json.loads(REFERENCE.read_text(encoding="utf-8"), object_pairs_hook=compare_runs.unique_object)
        rows = measure(args.runner.resolve(strict=True), args.boot.resolve(strict=True),
                       args.tracks.resolve(strict=True), args.timeout)
        verify(rows, reference)
    except (OSError, ValueError, OverflowError, subprocess.SubprocessError) as exc:
        print(f"response: {exc}", file=sys.stderr)
        return 1
    if args.json:
        for row in rows:
            print(json.dumps(row, sort_keys=True))
    else:
        print("Matched 48 previews from three runs. Columns show changed RGB pixels.")
        print("Request   Frame   Visit    Coast/Up   Coast/Up+Right   Up/Up+Right")
        for row in rows:
            a, b, c = (row["pairs"][f"{x}_{y}"]["pixels"] for x, y in PAIRS)
            print(f"{row['request']:7} {row['frame']:7} {row['visit']:7} {a:11} {b:16} {c:13}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
