"""tools/check_saves.py reads a memory unit's file system and the runner's bus log as they are."""

import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import check_saves  # noqa: E402

BLOCK = check_saves.BLOCK


def fake_boot():
    """A buffer with the three strings where the boot file has them; nothing else from it."""
    boot = bytearray(0x00100000)
    for address, text in ((check_saves.FILE_NAME, b"SWDEMOLI.TIO"), (check_saves.UNIT_TEXT, b"SW Demolition"),
                          (check_saves.CONSOLE_TEXT, b"Star Wars Demolition"), (check_saves.LOADED, b"loaded")):
        boot[address - check_saves.BASE:address - check_saves.BASE + len(text) + 1] = text + b"\0"
    return bytes(boot)


def unit(blocks=(199, 198, 197, 196, 195, 194), size=None, name=b"SWDEMOLI.TIO", kind=0x33, extra=False):
    """A formatted unit with one file, as a Visual Memory lays it out."""
    image = bytearray(256 * BLOCK)
    root = 255 * BLOCK
    image[root:root + 16] = b"\x55" * 16
    struct.pack_into("<12H", image, root + 0x40, 255, 0, 255, 254, 1, 253, 13, 0, 200, 31, 0, 0)
    fat = [0xFFFC] * 256
    for b in range(242, 254):
        fat[b] = b - 1
    fat[241] = fat[254] = fat[255] = 0xFFFA
    for here, after in zip(blocks, blocks[1:]):
        fat[here] = after
    fat[blocks[-1]] = 0xFFFA
    struct.pack_into("<256H", image, 254 * BLOCK, *fat)
    entry = bytearray(32)
    entry[0] = kind
    struct.pack_into("<H", entry, 2, blocks[0])
    entry[4:16] = name
    entry[0x10:0x18] = bytes.fromhex("2000010100000905")
    struct.pack_into("<HH", entry, 0x18, len(blocks) if size is None else size, 0)
    image[253 * BLOCK:253 * BLOCK + 32] = entry
    if extra:
        image[253 * BLOCK + 32:253 * BLOCK + 64] = entry
    first = blocks[0] * BLOCK
    image[first:first + 13] = b"SW Demolition"
    image[first + 16:first + 36] = b"Star Wars Demolition"
    return bytes(image)


class RunnerPaths(unittest.TestCase):
    def test_relative_inputs_survive_the_change_of_directory(self):
        with tempfile.TemporaryDirectory() as tmp:
            previous = Path.cwd()
            try:
                os.chdir(tmp)
                tracks = Path("disc files")
                tracks.mkdir()
                (tracks / "marker").write_text("present", encoding="ascii")
                # Python stands in for the runner and this script for its boot file.
                boot = Path("probe.py")
                boot.write_text(
                    "import os, pathlib\n"
                    "disc = pathlib.Path(os.environ['KR_DISC'])\n"
                    "print('cycle target at virtual cycle', (disc / 'marker').read_text())\n",
                    encoding="ascii")
                log = check_saves.run(Path(sys.executable), boot, tracks, Path(tmp), 1, "")
                self.assertIn("cycle target at virtual cycle present", log)
                exe = Path(sys.executable)
                with patch.dict(os.environ, {"PATH": str(exe.parent) + os.pathsep + os.environ["PATH"]}):
                    log = check_saves.run(exe.name, boot, tracks, Path(tmp), 1, "")
                self.assertIn("cycle target at virtual cycle present", log)
            finally:
                os.chdir(previous)


class ReadUnit(unittest.TestCase):
    def test_the_games_file(self):
        save = check_saves.read_unit(unit(), fake_boot())
        self.assertEqual(save["name"], "SWDEMOLI.TIO")
        self.assertEqual(save["blocks"], [199, 198, 197, 196, 195, 194])
        self.assertEqual(save["stamp"], "2000010100000905")
        self.assertEqual((save["unit_text"], save["console_text"]), ("SW Demolition", "Star Wars Demolition"))

    def test_what_is_refused(self):
        boot = fake_boot()
        for image in (unit()[:-1], b"\0" * len(unit()), unit(size=5), unit(name=b"OTHERFILE.TIO"),
                      unit(kind=0xCC), unit(extra=True)):
            with self.assertRaises(ValueError):
                check_saves.read_unit(image, boot)
        broken = bytearray(unit())
        broken[199 * BLOCK:199 * BLOCK + 2] = b"XX"            # the unit's description
        with self.assertRaises(ValueError):
            check_saves.read_unit(bytes(broken), boot)


class Logs(unittest.TestCase):
    LOG = (
        "maple: frame 3 to 20 command 01 words 0 -> 05 from 21 words 28\n"
        "maple: frame 307 to 01 command 0B words 2 00000002 000000FF -> 08 from 01 words 130\n"
        "maple: frame 597 to 01 command 0C words 34 00000002 000100C7 -> 07 from 01 words 0\n"
        "maple: frame 600 to 01 command 0D words 2 00000002 000400C7 -> 07 from 01 words 0\n"
        "maple: frame 601 to 41 command 0B words 2 00000002 000000C7 -> none\n"
        "calls: #3 call 8c05fec0 cycle=1556424866 pr=8c06adde r4=8cfffac4 r5=5000001b r6=00000000 r7=8c0dcebb\n"
        "calls: #3 ret  8c05fec0 cycle=1600000000 r0=00000001\n"
        'calls: #4 call 8c05fec0 cycle=1679771679 pr=8c06abd4 r4=8c0dcc34"Star Wars" r5=50007859 r6=0 r7=0\n'
    )

    def test_requests_to_the_unit(self):
        self.assertEqual(check_saves.unit_requests(self.LOG),
                         [(307, "0B", 255, 0, "08"), (597, "0C", 199, 1, "07"), (600, "0D", 199, 4, "07")])

    def test_message_boxes(self):
        self.assertEqual(check_saves.prompts(self.LOG),
                         [(check_saves.OFFER, 0x8CFFFAC4), (check_saves.LOADED_AT, check_saves.LOADED)])

    def test_storage_on_the_bus(self):
        # Reads, writes and Get Last Error to a unit in any socket count; Device Info does not.
        self.assertEqual(check_saves.storage_frames(self.LOG), ["307", "597", "600", "601"])
        self.assertEqual(check_saves.storage_frames(
            "maple: frame 9 to 01 command 01 words 0 -> 05 from 01 words 28\n"
            "maple: frame 10 to 42 command 0A words 1 00000002 -> 08 from 42 words 7\n"), ["10"])

    def test_what_the_native_library_did(self):
        log = ("backup: drive 0 size -> 0000000f\n"
               "backup: drive 0 mount -> 00000000\n"
               "backup: drive 0 save SWDEMOLI.TIO 6 blocks -> 00000000\n"
               "backup: drive 3 taken out\n"
               "backup: drive 1 load SWDEMOLI.TIO 0 blocks -> ffffff05\n")
        self.assertEqual(check_saves.operations(log),
                         [(0, "size", None, None, 15), (0, "mount", None, None, 0),
                          (0, "save", "SWDEMOLI.TIO", 6, 0), (1, "load", "SWDEMOLI.TIO", 0, 0xFFFFFF05)])


if __name__ == "__main__":
    unittest.main()
