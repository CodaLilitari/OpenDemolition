"""tools/dump_textures.py: each case's script, then the drive, into one folder."""

from pathlib import Path
import subprocess
import sys
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import check_startup  # noqa: E402
import dump_textures  # noqa: E402


def frames(script):
    return [int(event.split(":")[0]) for event in script.split(",")]


class DumpTexturesTest(unittest.TestCase):
    def test_every_case_ends_before_the_drive(self):
        drive = frames(dump_textures.TOUR)
        self.assertEqual(drive, sorted(drive))
        self.assertEqual(dump_textures.TOUR.rsplit(":", 1)[1], "0000")       # nothing held at the end
        for case in dump_textures.ARENAS + dump_textures.CONTROLS:
            script = check_startup.CASES[case][1]
            self.assertLess(max(frames(script)), drive[0], case)
            self.assertEqual(frames(script), sorted(frames(script)), case)

    def run_main(self, codes, *extra, display=":0"):
        calls = []

        def fake(command, env, **kwargs):
            calls.append((command, env["KR_MAPLE_SCRIPT"], env["SWD_INSTANT_FILES"], env["SWD_FRESH_INPUT"]))
            code = codes[len(calls) - 1]
            return subprocess.CompletedProcess(command, code, "", f"katana-recomp: {len(calls)} textures written to x\n")

        environ = {"DISPLAY": display} if display else {}
        with mock.patch.object(dump_textures.subprocess, "run", side_effect=fake), \
                mock.patch.dict(dump_textures.os.environ, environ, clear=True), \
                mock.patch("sys.stdout"), mock.patch("sys.stderr"):
            status = dump_textures.main(["play", "boot", "tracks", "out", *extra])
        return status, calls

    def test_runs_each_case_into_one_folder(self):
        cases = dump_textures.ARENAS + dump_textures.CONTROLS
        status, calls = self.run_main([0] * len(cases))
        self.assertEqual(status, 0)
        self.assertEqual(len(calls), len(cases))
        for (command, script, instant, fresh), case in zip(calls, cases):
            self.assertEqual(script, check_startup.CASES[case][1] + "," + dump_textures.TOUR)
            self.assertEqual((instant, fresh), ("1", "1"))
            self.assertEqual(command[0], "play")
            self.assertEqual(command[command.index("--dump-textures") + 1], "out")
            self.assertEqual(command[command.index("--frames") + 1], "6700")

    def test_one_case_and_a_failure(self):
        status, calls = self.run_main([3], "--case", "hoth", "--frames", "5000")
        self.assertEqual(status, 1)
        self.assertEqual(len(calls), 1)
        self.assertTrue(calls[0][1].startswith(check_startup.CASES["hoth"][1] + ","))
        self.assertEqual(calls[0][0][calls[0][0].index("--frames") + 1], "5000")

    @unittest.skipIf(dump_textures.os.name == "nt", "no X display to look for on Windows")
    def test_xvfb_without_a_display(self):
        _, calls = self.run_main([0], "--case", "frames", display=None)
        self.assertEqual(calls[0][0][0], "xvfb-run")
        _, calls = self.run_main([0], "--case", "frames")
        self.assertEqual(calls[0][0][0], "play")


if __name__ == "__main__":
    unittest.main()
