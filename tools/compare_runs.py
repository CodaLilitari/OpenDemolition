#!/usr/bin/env python3
"""Check a full OpenDemolition JSON Lines report against the recorded run or a second report."""

import argparse
import hashlib
import json
from pathlib import Path
import sys

if __package__:
    from . import check_startup as check
else:
    import check_startup as check


REFERENCE = check.ROOT / "data/summary-sha256-us-v1.001.json"
COMMON = {"cycles", "dma_reads", "frame", "hits", "music", "probes", "render_requests",
          "sq", "ta", "ta_blocks", "yuv"}


def digest(value):
    encoded = json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False)
    return hashlib.sha256(encoded.encode("ascii")).hexdigest()


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("duplicate JSON key")
        result[key] = value
    return result


def read_report(path):
    """Require all cases, including the optional counters and final motion comparison."""
    raw = path.read_bytes()
    # Windows PowerShell can redirect native stdout to UTF-16 with a BOM.
    encoding = "utf-16" if raw.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig"
    cases = {}
    for number, line in enumerate(raw.decode(encoding).splitlines(), 1):
        try:
            row = json.loads(line, object_pairs_hook=unique_object)
            if not isinstance(row, dict) or not isinstance(row.get("case"), str) or row["case"] not in check.CASES:
                raise ValueError("expected a known case")
            name = row["case"]
            if name in cases:
                raise ValueError(f"duplicate case {name}")
            required = COMMON.copy()
            if name in check.LOADED:
                required.add("resources")
            if name in check.motion.CASES:
                required.add("motion")
            if name == "steer":
                required.add("comparisons")
            if missing := required.difference(row):
                raise ValueError(f"{name} missing {', '.join(sorted(missing))}")
            digest(row)  # Reject nonfinite numbers even in a two-report comparison.
        except (ValueError, RecursionError) as exc:
            raise ValueError(f"{path} line {number}: {exc}") from exc
        cases[name] = row
    if missing := check.CASES.keys() - cases.keys():
        raise ValueError(f"{path} missing cases {', '.join(sorted(missing))}")
    return cases


def differences(cases, other=None):
    if other is None:
        expected = json.loads(REFERENCE.read_text(encoding="utf-8"), object_pairs_hook=unique_object)
        if not isinstance(expected, dict) or expected.keys() != check.CASES.keys():
            raise ValueError("reference case list differs from the checker")
        for name in check.CASES:
            if digest(cases[name]) != expected[name]:
                yield f"{name} differs from the reference"
        return

    for name in check.CASES:
        left, right = cases[name], other[name]
        changed = [key for key in sorted(left.keys() | right.keys())
                   if key not in left or key not in right or digest(left[key]) != digest(right[key])]
        if changed:
            yield f"{name} differs in {', '.join(changed)}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path, help="output from check_startup.py --suite all --queues --texture-probes")
    parser.add_argument("--against", type=Path, help="compare directly to this full report instead of the reference")
    args = parser.parse_args()
    try:
        cases = read_report(args.report)
        other = read_report(args.against) if args.against else None
        changes = list(differences(cases, other))
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    if changes:
        print("\n".join(changes), file=sys.stderr)
        return 1
    target = "the other report" if other is not None else "the US V1.001 reference"
    print(f"All {len(cases)} cases match {target}.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
