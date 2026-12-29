"""Tests of tools/compare_players.py with players that only write what one would. No disc is needed."""

import contextlib
import io
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
before = sys.path[:]
sys.path.insert(0, str(ROOT / "tools"))
import compare_players  # noqa: E402
sys.path[:] = before                                # It adds Katana's tools, and there is a test_play.py among them, too.

# Four frames, and the word that one of them is given differs. It fails if anything reaches it that is not for it.
PLAYER = """import os, sys
wrong = [name for name in os.environ if name.startswith(("PORT_", "SWD_")) or name in ("KR_MAPLE_MEMORY", "KR_STRAY")]
if wrong or not os.environ["KR_DISC"].endswith("a disc.chd"): sys.exit(f"{wrong} or the wrong disc")
with open(os.environ["KR_STATE_HASHES"], "w") as out:
    for frame in range(1, 5):
        out.write(f"{frame} {os.environ['KR_CYCLES']} {sys.argv[1] if frame == 3 else 'same'}\\n")
sys.exit(int(sys.argv[2]))
"""


class Players(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name).resolve()
        (self.folder / "player.py").write_text(PLAYER, encoding="utf-8")
        (self.folder / "a disc.chd").write_bytes(b"")

    def compare(self, one, other, cases="retry,saves2"):
        said = io.StringIO()
        with mock.patch.dict(os.environ, {"KR_STRAY": "1", "SWD_FRESH_INPUT": "1"}), contextlib.redirect_stdout(said):
            status = compare_players.main([*(f'"{sys.executable}" "{self.folder / "player.py"}" {how}' for how in (one, other)),
                                           str(self.folder / "a disc.chd"), "--work", str(self.folder / "work"), "--cases", cases])
        return status, said.getvalue()

    @unittest.skipIf(os.name == "nt", "a command with quotes is for a POSIX shell")
    def test_the_same_and_another(self):
        status, said = self.compare("a 0", "a 0")
        self.assertEqual((status, said.count("4 frames, all the same"), said.splitlines()[-1]),
                         (0, 2, "In all 8 frames. Runs that differ: 0 of 2"), said)
        status, said = self.compare("a 0", "b 0", "retry")
        self.assertEqual(status, 1)
        self.assertIn("retry: 1 of 4 frames differ, first 3", said)

    @unittest.skipIf(os.name == "nt", "a command with quotes is for a POSIX shell")
    def test_one_that_fails(self):
        status, said = self.compare("a 0", "a 5", "retry")
        self.assertEqual(status, 1)
        self.assertIn("retry: ended with 0 and 5", said)

    def test_what_cannot_be(self):
        for more in (["--cases", "no-such-run", "--work", str(self.folder)], ["--cases", "retry", "--work", str(ROOT / "work")]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                compare_players.main(["one", "other", str(self.folder / "a disc.chd"), *more])
        self.assertFalse((ROOT / "work").exists())


if __name__ == "__main__":
    unittest.main()
