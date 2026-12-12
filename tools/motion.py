"""Compare position samples at the same post-update call in three US V1.001 runs."""

import hashlib
import math
import re
import struct


CASES = ("frames", "drive", "steer")
ENTRY = "8c07f840"
VECTORS = f"{ENTRY}:r4+00000050,{ENTRY}:8c20bfa4"
ROW = re.compile(r"vec ([01]) pc=8c07f840 hit=(\d+) cycle=(\d+) pr=8c05034e address=([0-9a-f]{8}) "
                 r"words=([0-9a-f]{8}),([0-9a-f]{8}),([0-9a-f]{8})")
FRAME = 200_000_000 // 60


def samples(log, count):
    rows = ROW.findall(log)
    if not 700 <= count <= 1024 or len(rows) != count * 2:
        raise ValueError("incomplete position trace")
    result = []
    for i in range(count):
        a, b = rows[2 * i:2 * i + 2]
        cycle = int(a[2])
        if (a[:2] != ("0", str(i + 1)) or b[:2] != ("1", str(i + 1))
                or a[2] != b[2] or (result and cycle <= result[-1][0])
                or a[3] != "8c6e7010" or b[3] != "8c20bfa4"):
            raise ValueError("position sample order, caller or address changed")
        raw = bytes.fromhex("".join(a[4:] + b[4:]))
        xyz = struct.unpack(">6f", raw)
        if not all(math.isfinite(x) for x in xyz):
            raise ValueError("nonfinite position sample")
        result.append((cycle, xyz, raw))
    return result


def summary(points):
    # Hash the six raw register words per observation in display order.
    digest = hashlib.sha256(b"".join(point[2] for point in points))
    return dict(samples=len(points), sha256=digest.hexdigest(),
                final=[round(value, 5) for value in points[-1][1]])


def compare(paths):
    """Compare matching visit indices. Cycle numbers can differ after the input."""
    results = {}
    for left, right in (("frames", "drive"), ("drive", "steer"), ("frames", "steer")):
        a, b = paths[left], paths[right]
        if len(a) != len(b):
            raise ValueError("position traces have different lengths")
        first = next((i for i, (x, y) in enumerate(zip(a, b)) if x[2] != y[2]), None)
        if first is None or first < 100 or not all(4000 <= p[first][0] // FRAME < 4020 for p in (a, b)):
            raise ValueError("expected a shared prefix and a response to the frame 4000 input")
        # Compare the same visit well inside the held interval and after release.
        if not all(4000 <= p[450][0] // FRAME < 4350 <= p[-1][0] // FRAME for p in (a, b)):
            raise ValueError("position samples miss the input interval")
        distances = []
        for i in (450, -1):
            for offset in (0, 3):
                d = math.dist(a[i][1][offset:offset + 3], b[i][1][offset:offset + 3])
                if d < 1.0:
                    raise ValueError("expected distinct player and camera positions")
                distances.append(round(d, 4))
        results[f"{left}_{right}"] = dict(first_hit=first + 1, held=distances[:2], final=distances[2:])
    return results
