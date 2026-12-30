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
    defines, also_offers = [], 0

    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.folder.cleanup)
        cls.exe = Path(cls.folder.name) / ("reader.exe" if os.name == "nt" else "reader")
        subprocess.run([CC, "-std=c11", "-O2", *cls.defines, "-D_CRT_SECURE_NO_WARNINGS", "-Wall", "-Wextra", "-Werror", "-UNDEBUG",
                        "-I", INCLUDE, ROOT / "tests/test_pad_reader.c", "-o", cls.exe], check=True, timeout=120)

    def run_it(self, *args, **asked):
        env = {k: v for k, v in os.environ.items() if k not in ("SWD_FRESH_INPUT", "SWD_FULL_RATE", "SWD_QUICK_LOADING")} | asked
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
                result = self.run_it(reader, player, classic, online, agreed, **({} if fresh is None else {"SWD_FRESH_INPUT": fresh}))
                self.assertEqual(result.stdout.strip().split(", ")[:2], [reader, f"offers {offers | self.also_offers}"], result.stderr)
                self.assertEqual(result.returncode, 0)


class StandaloneReader(PadReader):
    defines, also_offers = ["-DKR_STANDALONE"], 2 | 4

    def test_which_features_the_port_has(self):
        both = {"SWD_FULL_RATE": "1", "SWD_QUICK_LOADING": "1"}
        # full rate, quick loading, offered online, player build, classic mode, online, bits agreed, what is asked for
        for full, quick, offers, player, classic, online, agreed, asked in (
                (1, 1, 7, 1, 0, 0, 0, {}),                              # a player, offline
                (0, 0, 7, 1, 1, 0, 0, {}),                              # classic mode is the original game
                (0, 0, 7, 0, 0, 0, 0, {}),                              # the headless checks
                (1, 0, 7, 0, 0, 0, 0, {"SWD_FULL_RATE": "1"}),          # unless they ask
                (0, 1, 7, 0, 0, 0, 0, {"SWD_QUICK_LOADING": "1"}),
                (0, 1, 5, 1, 0, 0, 0, {"SWD_FULL_RATE": "0"}),          # a player can be told not to, and then does not offer it
                (1, 0, 3, 1, 0, 0, 0, {"SWD_QUICK_LOADING": "0"}),
                (1, 1, 7, 1, 0, 1, 7, {}),                              # online, all have both
                (0, 1, 7, 1, 0, 1, 5, {}),                              # one of them wants the console's rate
                (1, 0, 7, 1, 0, 1, 3, {}),
                (0, 0, 7, 1, 0, 1, 1, both),                            # the agreement counts, not the setting
                (1, 1, 1, 1, 0, 1, 7, dict.fromkeys(both, "0"))):
            with self.subTest(player=player, classic=classic, online=online, agreed=agreed, asked=asked):
                result = self.run_it("newest", player, classic, online, agreed, **asked)
                self.assertEqual(result.stdout.strip().split(", ")[1:],
                                 [f"offers {offers}", f"full rate {full}", f"quick loading {quick}"], result.stderr)

    def test_all_classic_reader_and_writer_positions(self):
        result = self.run_it("slots")
        self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
