#!/usr/bin/env python3
"""Check saving: a new memory unit, the save the game makes on it, and the game loading that save at
its next start. Needs a trace build with Katana's memory unit (3f42a9a or later).

On the baseline the game's own save library talks to the unit over the bus, and the check follows
its requests. With --native the runner was built with native/backup-us-v1.001.csv, so Katana's
native save library does it: then nothing about the unit's storage may go over the bus, and the
unit must come out the same as the baseline's, byte for byte.

Each run gets a fresh folder outside the checkout for the unit (Katana's KR_MAPLE_MEMORY). The first
run answers Yes when the game offers to create its save; the second starts the game again on the
same unit. Nothing from the disc or the unit is written anywhere else: what is printed is counts,
names the game itself wrote, and digests.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

if __package__:
    from . import check_startup as check
else:
    import check_startup as check


REFERENCE = check.ROOT / "data/saves-us-v1.001.json"
BASE = 0x8C010000
PROMPT = 0x8C05FEC0          # the game's message box: it returns the choice
OFFER = 0x8C06ADDE           # its return address when the game offers to create a save, with the text
CREATE = 0x8C0DCE70          # "No Star Wars Demolition game detected on VMU in Port %c Expansion Socket %d. ..."
LOADED_AT = 0x8C06ABD4       # its return address when the game says the save loaded, with the text
LOADED = 0x8C0DCC34          # "Star Wars Demolition game loaded successfully."
FILE_NAME = 0x8C0DB718       # "SWDEMOLI.TIO"
UNIT_TEXT = 0x8C0DB740       # the description for the unit's own screen
CONSOLE_TEXT = 0x8C0DB728    # the description for the console's file manager
BLOCK = 512
CREATE_RUN = 2_600_000_000   # to frame 780
LOAD_RUN = 2_000_000_000     # to frame 600
# Start as in the startup cases; when the offer appears, Left to Yes and A.
CREATE_SCRIPT = check.START + ",@8c05fec0,30:0040,36:0000,60:0004,66:0000"
BACKUP = re.compile(r"^backup: drive (\d) (\w+)(?: (\S+) (\d+) blocks)? -> ([0-9a-f]{8})$", re.MULTILINE)
FRAME = re.compile(r"^maple: frame (\d+) to (\w\w) command (\w\w) words (\d+)(?: (\w{8}))?(?: (\w{8}))? -> (\w\w|none)",
                   re.MULTILINE)


def text_at(boot, address):
    data = boot[address - BASE:address - BASE + 256]
    return data.split(b"\0", 1)[0].decode("ascii")


def run(runner, boot, tracks, units, cycles, script):
    # Each child runs in a fresh directory. Resolve inputs in the caller's directory.
    # Leave a bare executable name available for the system PATH lookup.
    if Path(runner).is_file() or Path(runner).parent != Path("."):
        runner = Path(runner).resolve(strict=True)
    boot = Path(boot).resolve(strict=True)
    tracks = Path(tracks).resolve(strict=True)
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    env.update(KR_DISC=str(tracks), KR_CYCLES=str(cycles), KR_TIMEOUT="600", KR_MAPLE_SCRIPT=script,
               KR_MAPLE_MEMORY=str(units), KR_LOG_MAPLE="1", KR_CALLS=f"{PROMPT:08x}", KR_ABORT_ON_MENU="1",
               KR_LOG_BACKUP="1")
    with tempfile.TemporaryDirectory(prefix="swd-saves-run-") as tmp:
        result = subprocess.run([runner, boot], env=env, cwd=tmp, capture_output=True, text=True,
                                errors="replace", timeout=700)
    log = result.stdout + result.stderr
    if result.returncode or "cycle target at virtual cycle" not in log:
        raise RuntimeError(f"the runner stopped with status {result.returncode}\n{log[-3000:]}")
    return log


def unit_requests(log):
    """The frames sent to the unit in port A's socket 1: (frame, command, block, phase, reply)."""
    out = []
    for frame, to, command, words, function, location, reply in FRAME.findall(log):
        if to != "01" or command not in ("0B", "0C", "0D"):
            continue
        where = int(location, 16)
        out.append((int(frame), command, where & 0xFFFF, where >> 16 & 0xFF, reply))
    return out


def storage_frames(log):
    """Frames to any unit's storage function: Get Media Info, Block Read, Block Write, Get Last Error."""
    return [frame for frame, to, command, *_ in FRAME.findall(log)
            if int(to, 16) & 0x3F in (1, 2) and command in ("0A", "0B", "0C", "0D")]


def operations(log):
    """What the native library reported: (drive, operation, name, blocks, result)."""
    return [(int(d), what, name or None, int(blocks) if blocks else None, int(result, 16))
            for d, what, name, blocks, result in BACKUP.findall(log)]


def prompts(log):
    """Each message box the game opened: its return address, and the text's address or a buffer's."""
    return [(int(pr, 16), int(r4, 16)) for pr, r4 in
            re.findall(rf"calls: #\d+ call {PROMPT:08x} cycle=\d+ pr=([0-9a-f]{{8}}) r4=([0-9a-f]{{8}})", log)]


def read_unit(image, boot):
    """The save the game made, from the unit's own file system. Raises ValueError if it is not there."""
    if len(image) != 256 * BLOCK or image[255 * BLOCK:255 * BLOCK + 16] != b"\x55" * 16:
        raise ValueError("the unit is not a formatted image")
    root = image[255 * BLOCK:]
    fat_at, fat_size, dir_at, dir_size = struct.unpack_from("<HHHH", root, 0x46)
    fat = struct.unpack_from("<256H", image, fat_at * BLOCK)
    entries = []
    for b in range(dir_at, dir_at - dir_size, -1):
        for i in range(BLOCK // 32):
            entry = image[b * BLOCK + 32 * i:b * BLOCK + 32 * (i + 1)]
            if any(entry):
                entries.append(entry)
    if len(entries) != 1:
        raise ValueError(f"{len(entries)} files on the unit, expected the game's one")
    entry = entries[0]
    kind, protect, first = entry[0], entry[1], struct.unpack_from("<H", entry, 2)[0]
    name = entry[4:16].decode("ascii")
    size, header = struct.unpack_from("<HH", entry, 0x18)
    if kind != 0x33 or protect or header or name != text_at(boot, FILE_NAME):
        raise ValueError(f"unexpected directory entry {entry.hex()}")
    chain, block = [], first
    while block != 0xFFFA and len(chain) <= 256:
        chain.append(block)
        block = fat[block]
    if len(chain) != size:
        raise ValueError(f"the FAT chain has {len(chain)} blocks, the directory says {size}")
    data = b"".join(image[b * BLOCK:(b + 1) * BLOCK] for b in chain)
    unit_text = data[0:16].split(b"\0", 1)[0].decode("ascii")
    console_text = data[16:48].split(b"\0", 1)[0].decode("ascii")
    if unit_text != text_at(boot, UNIT_TEXT) or console_text != text_at(boot, CONSOLE_TEXT):
        raise ValueError(f"unexpected descriptions {unit_text!r}, {console_text!r}")
    stamp = entry[0x10:0x18].hex()
    return dict(name=name, blocks=chain, stamp=stamp, unit_text=unit_text, console_text=console_text,
                data_sha256=hashlib.sha256(data).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("runner", type=Path, help="trace executable built from this boot file (Katana 3f42a9a or later)")
    parser.add_argument("boot", type=Path, help="US V1.001 boot executable")
    parser.add_argument("tracks", type=Path, help="directory produced by dcdisc.py tracks")
    parser.add_argument("--native", action="store_true",
                        help="the runner was built with native/backup-us-v1.001.csv (Katana's native save library)")
    args = parser.parse_args()
    try:
        check.verify_inputs(args.boot, args.tracks)
        boot = args.boot.read_bytes()
        with tempfile.TemporaryDirectory(prefix="swd-saves-") as tmp:
            units = Path(tmp)
            # 1. A new unit: the game offers to create its save, and writes it.
            log = run(args.runner, args.boot, args.tracks, units, CREATE_RUN, CREATE_SCRIPT)
            if f"memory unit in port A, socket 1: {units}/A1.bin (new)" not in log:
                raise ValueError("the runner made no new unit: rebuild it with Katana 3f42a9a or later")
            if [pr for pr, _ in prompts(log)] != [OFFER]:
                raise ValueError(f"expected the offer to create a save, got message boxes {prompts(log)}")
            image = (units / "A1.bin").read_bytes()
            save = read_unit(image, boot)
            name = text_at(boot, FILE_NAME)
            if args.native:
                if storage_frames(log) or operations(log) != [(0, "size", None, None, 15), (0, "mount", None, None, 0),
                                                              (0, "save", name, len(save["blocks"]), 0)]:
                    raise ValueError(f"expected the native library to size, mount and save, and nothing on the bus: "
                                     f"{operations(log)}, {len(storage_frames(log))} frames")
                how = "by the native library, nothing on the bus"
            else:
                requests = unit_requests(log)
                writes = [r for r in requests if r[1] == "0C"]
                stored = [r[2] for r in requests if r[1] == "0D" and r[4] == "07"]
                if any(r[4] != "07" for r in writes) or len(writes) != 4 * len(stored) or operations(log):
                    raise ValueError("a block write went wrong")
                directory = [b for b in stored if b not in save["blocks"]]
                read_back = [r[2] for r in requests if r[1] == "0B" and r[0] > min(w[0] for w in writes)]
                if sorted(set(stored) - set(directory)) != sorted(save["blocks"]) or read_back != save["blocks"]:
                    raise ValueError(f"stored {stored}, read back {read_back}, the file is {save['blocks']}")
                how = f"also stored {', '.join(map(str, directory))}"
            print(f"created {save['name']} in blocks {save['blocks'][0]} to {save['blocks'][-1]} "
                  f"({len(save['blocks'])} blocks; {how}), "
                  f"stamped {save['stamp']}: {save['unit_text']!r}, {save['console_text']!r}")
            reference = json.loads(REFERENCE.read_text(encoding="utf-8"))
            unit_sha256 = hashlib.sha256(image).hexdigest()
            if (save["data_sha256"], unit_sha256) != (reference["file_sha256"], reference["unit_sha256"]):
                raise ValueError(f"the unit differs from the baseline's: file {save['data_sha256']}, unit {unit_sha256}")
            print(f"  the same unit as the baseline's, byte for byte (sha256 {unit_sha256[:16]}...)")

            # 2. The next start on the same unit: the game reads the save and says so.
            log = run(args.runner, args.boot, args.tracks, units, LOAD_RUN, check.START)
            if prompts(log) != [(LOADED_AT, LOADED)]:
                raise ValueError(f"expected the game to say it loaded, got message boxes {prompts(log)}")
            if args.native:
                if storage_frames(log) or operations(log) != [(0, "size", None, None, 15), (0, "mount", None, None, 0),
                                                              (0, "load", name, 0, 0)]:
                    raise ValueError(f"expected the native library to size, mount and load, and nothing on the bus: "
                                     f"{operations(log)}, {len(storage_frames(log))} frames")
            else:
                reads = [r[2] for r in unit_requests(log) if r[1] == "0B"]
                if not set(save["blocks"]) <= set(reads) or any(r[1] != "0B" for r in unit_requests(log)):
                    raise ValueError(f"the second start read {reads} and should only read")
            if (units / "A1.bin").read_bytes() != image:
                raise ValueError("loading changed the unit")
            print(f"loaded: {text_at(boot, LOADED)!r}, the unit unchanged")
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as exc:
        print(f"save check failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
