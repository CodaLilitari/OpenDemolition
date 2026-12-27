"""Run the reader of controller snapshots (native/swd_pad.c) without SDL, a game build or disc data."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
INCLUDE = ROOT / "katana-recomp/runtime/include"
CC = shutil.which(os.environ.get("CC", "clang" if os.name == "nt" else "cc"))
if not CC and os.name == "nt" and not os.environ.get("CC"):
    CC = shutil.which(str(Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "LLVM/bin/clang.exe"))


@unittest.skipUnless(CC and (INCLUDE / "kr/kr_overlay.h").is_file(), "needs a C compiler and Katana's headers")
class PadReader(unittest.TestCase):
    defines = []

    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.folder.cleanup)
        cls.exe = Path(cls.folder.name) / ("reader.exe" if os.name == "nt" else "reader")
        subprocess.run([CC, "-std=c11", "-O2", *cls.defines, "-D_CRT_SECURE_NO_WARNINGS", "-Wall", "-Wextra", "-Werror", "-UNDEBUG",
                        "-I", INCLUDE, ROOT / "tests/test_pad_reader.c", "-o", cls.exe], check=True, timeout=120)

    def run_it(self, *args, fresh=None):
        env = {k: v for k, v in os.environ.items() if k != "SWD_FRESH_INPUT"}
        if fresh is not None:
            env["SWD_FRESH_INPUT"] = fresh
        return subprocess.run([self.exe, *map(str, args)], env=env, capture_output=True, text=True, timeout=60)

    def test_newest_reading_and_no_press_lost(self):
        result = self.run_it()
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_which_reader_the_game_gets(self):
        # expected reader, offered online, player build, classic mode, online, bits agreed, SWD_FRESH_INPUT
        for reader, offers, player, classic, online, agreed, fresh in (
                ("newest", 1, 1, 0, 0, 0, None),        # a player, offline
                ("own", 1, 1, 1, 0, 0, None),           # classic mode is the original game
                ("own", 1, 0, 0, 0, 0, None),           # the headless checks
                ("newest", 1, 0, 0, 0, 0, "1"),         # unless they ask
                ("own", 0, 0, 0, 0, 0, "0"),
                ("own", 0, 1, 0, 0, 0, "0"),            # a player can be told not to, and then offers nothing
                ("newest", 1, 1, 0, 1, 1, None),        # online, both have it
                ("own", 1, 1, 0, 1, 0, None),           # online with v0.3.x
                ("own", 1, 1, 0, 1, 2, None),           # what is agreed is something else
                ("newest", 1, 1, 0, 1, 3, None),
                ("own", 1, 1, 0, 1, 0, "1"),            # the agreement counts, not the setting
                ("newest", 0, 1, 0, 1, 1, "0")):
            with self.subTest(player=player, classic=classic, online=online, agreed=agreed, fresh=fresh):
                result = self.run_it(reader, player, classic, online, agreed, fresh=fresh)
                self.assertEqual(result.stdout.strip(), f"{reader}, offers {offers}", result.stderr)
                self.assertEqual(result.returncode, 0)


class StandaloneReader(PadReader):
    defines = ["-DKR_STANDALONE"]

    def test_all_classic_reader_and_writer_positions(self):
        result = self.run_it("slots")
        self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
