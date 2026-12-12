#!/usr/bin/env python3
"""Check the US V1.001 TERR containers in place. Print layout metadata only."""

import argparse
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import struct
import sys


ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "data/disc-files-us-v1.001.tsv"
TRACK_LBA = 375479
SECTOR = 2048
MAX_SIZE = 8 * 1024 * 1024


def chunks(data, start, end):
    """Iterate direct children, keeping sizes inside their parent including padding."""
    if not 0 <= start <= end <= len(data):
        raise ValueError("invalid container bounds")
    while start < end:
        if end - start < 8:
            raise ValueError(f"short header at {start:#x}")
        tag, length = struct.unpack_from(">4sI", data, start)
        if any(c < 32 or c > 126 for c in tag):
            raise ValueError(f"invalid chunk name at {start:#x}")
        payload = start + 8
        stop = payload + length
        padded = stop + (length & 1)
        if padded > end:
            raise ValueError(f"chunk exceeds container at {start:#x}")
        if padded > stop and data[stop] != 0:
            raise ValueError(f"nonzero pad at {stop:#x}")
        yield tag, payload, stop
        start = padded


def bundle(data, start, end):
    parts = list(chunks(data, start + 4, end))
    tags = [tag for tag, _, _ in parts]
    if tags not in ([b"BIN ", b"ANM "], [b"BIN ", b"ANM ", b"SND "]):
        raise ValueError(f"unexpected XOBF children at {start:#x}")
    _, base, stop = parts[0]
    if stop - base < 24:
        raise ValueError(f"short BIN table header at {base:#x}")
    # Offsets in this payload are little-endian, unlike the surrounding form.
    words = struct.unpack_from("<6I", data, base)
    tables = []
    # Each table ends in an extra offset to the next table or end of BIN.
    # Entries are relative to the table itself. Check the extent before reading.
    for count, offset, limit in zip(words[::2], words[1::2], (*words[3::2], stop - base)):
        header = 4 * (count + 1)
        if not (count and 24 <= offset < limit <= stop - base and not offset % 4
                and header <= limit - offset):
            raise ValueError(f"invalid BIN table at {base:#x}")
        previous = None
        for pos in range(base + offset, base + offset + header, 4):
            entry, = struct.unpack_from("<I", data, pos)
            if (previous is None and entry != header) or (previous is not None and entry <= previous):
                raise ValueError(f"invalid BIN record boundary at {pos:#x}")
            previous = entry
        if previous != limit - offset:
            raise ValueError(f"wrong terminal BIN offset at {base + offset:#x}")
        tables.append(dict(count=count, offset=offset))
    return dict(offset=start - 8, size=end - start + 8, bin_offset=base, tables=tables,
                parts={tag.decode().rstrip(): b - a for tag, a, b in parts})


def inspect(data):
    """Validate the observed layout only. No recursive traversal of arbitrary forms."""
    if not 12 <= len(data) <= MAX_SIZE:
        raise ValueError("invalid EXP size")
    if data[:4] != b"FORM" or data[8:12] != b"TERR" or struct.unpack_from(">I", data, 4)[0] != len(data) - 8:
        raise ValueError("expected a single complete FORM TERR")
    tags, bundles, objects, bspi = Counter(), [], 0, 0
    head = None
    for tag, a, b in chunks(data, 12, len(data)):
        tags[tag.decode()] += 1
        if tag == b"HEAD":
            if head is not None or b - a != 28:
                raise ValueError("duplicate or unexpected TERR HEAD")
            head = struct.unpack_from(">4H", data, a + 2)
        if tag != b"FORM":
            continue
        if b - a < 4:
            raise ValueError(f"short form at {a:#x}")
        kind = data[a:a + 4]
        if kind == b"XOBF":
            bundles.append(bundle(data, a, b))
        elif kind == b"OBJ ":
            children = [name for name, _, _ in chunks(data, a + 4, b)]
            if children not in ([b"HEAD"], [b"HEAD", b"BSPI"]):
                raise ValueError(f"unexpected OBJ children at {a:#x}")
            objects += 1
            bspi += len(children) == 2
        else:
            raise ValueError(f"unknown form at {a:#x}")
    if head is None or not bundles or head != (tags["XRTP"], tags["JUNC"], len(bundles), objects):
        raise ValueError("TERR HEAD counts disagree with the layout")
    return dict(size=len(data), chunks=tags, objects=objects, objects_with_bspi=bspi, bundles=bundles)


def survey(track, manifest=MANIFEST):
    """Use only the listed extents of track 15. Paths in the TSV are labels."""
    with manifest.open(encoding="ascii", newline="") as rows, track.open("rb") as image:
        for row in csv.DictReader(rows, delimiter="\t"):
            name = row["path"]
            if not name.endswith(".EXP"):
                continue
            size, lba = int(row["size"]), int(row["lba"])
            if lba < TRACK_LBA or not 12 <= size <= MAX_SIZE:
                raise ValueError(f"{name} outside expected track or size range")
            image.seek((lba - TRACK_LBA) * SECTOR)
            data = image.read(size)
            if len(data) != size or hashlib.sha256(data).hexdigest() != row["sha256"]:
                raise ValueError(f"{name} truncated or SHA-256 mismatch")
            yield dict(path=name, lba=lba, **inspect(data))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("track", type=Path, help="US V1.001 track15.iso from swd_disc.py tracks")
    args = parser.parse_args()
    try:
        files = list(survey(args.track))
        if len(files) != 10:
            raise ValueError(f"expected ten EXP files, found {len(files)}")
    except (OSError, ValueError, KeyError, csv.Error) as exc:
        print(f"layout check failed. {exc}", file=sys.stderr)
        return 1
    for record in files:
        print(json.dumps(record, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
