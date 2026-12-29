"""Exercises for the standalone game check. All inputs here are synthetic."""
from contextlib import redirect_stderr, redirect_stdout
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import check_native as check

LOG = (b"native C, verified 3813220 bytes of game data at 8c010000\n"
       b"katana-recomp: cycle target at virtual cycle 6000005749 (frame 1800)\n"
       b"katana-recomp: audio frames=8 peak=126 fnv64=0000000000000000\n")


class NativeCheck(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name).resolve()
        self.runner = self.folder / "runner"
        self.disc = self.folder / "owner image.chd"
        self.disc.write_bytes(b"input")
        self.runner.touch()

    def test_recordings_cover_the_input_scripts(self):
        expected = json.loads(check.REFERENCE.read_text(encoding="utf-8"))
        self.assertEqual(set(expected), set(check.CASES))
        for row in expected.values():
            self.assertEqual(set(row), {"pictures", "standard", "hd"})
            self.assertIsInstance(row["pictures"], str)         # The music is all that the two dumps have different.
            self.assertEqual(isinstance(row["standard"], str), isinstance(row["hd"], str))
            for value in row.values():
                digests = [value] if isinstance(value, str) else value
                self.assertIn(len(set(digests)), (1, len(check.DUMPS)))
                self.assertEqual(len(digests), len(set(digests)))
                for digest in digests:
                    self.assertRegex(digest, r"^[a-f0-9]{64}$")

    def test_either_dump_but_not_both_in_one_run(self):
        row = {"pictures": "p", "standard": ["first", "second"]}
        self.assertEqual(check.differences(row, {"pictures": "p", "standard": "second"}), ([], 1))
        self.assertEqual(check.differences(row, {"pictures": "p", "standard": "second"}, 1), ([], 1))
        self.assertEqual(check.differences(row, {"pictures": "p", "standard": "second"}, 0), (["standard"], 0))
        self.assertEqual(check.differences(row, {"pictures": "q", "standard": "third"}), (["pictures", "standard"], None))
        self.assertEqual(check.differences(row, {"pictures": "p"}), ([], None))

    def test_isolated_runner_and_line_endings(self):
        def fake(cmd, *, env, cwd, **kwargs):
            self.assertEqual(cmd, [self.runner])
            self.assertEqual(env["KR_DISC"], str(self.disc))
            self.assertEqual(env["KR_MAPLE_SCRIPT"], check.CASES["steer"][1])
            self.assertEqual((env["KR_AUDIO_HD"], env["KR_AUDIO_RAMP"]), ("1", "88"))
            for key in ("KR_STATE_SAVE", "SWD_FRESH_INPUT", "PORT_CHECK_CALL"):
                self.assertNotIn(key, env)
            self.assertEqual(Path(cwd).parent, self.folder)
            (Path(cwd) / env["KR_PICTURES"]).write_bytes(b"one\r\ntwo\r\n")
            (Path(cwd) / env["KR_AUDIO"]).write_bytes(b"mix")
            return subprocess.CompletedProcess(cmd, 0, LOG)

        with patch.dict(os.environ, KR_STATE_SAVE="3:bad", SWD_FRESH_INPUT="1", PORT_CHECK_CALL="bad"):
            with patch.object(subprocess, "run", fake):
                result = check.run_case(self.runner, self.disc, self.folder, "steer", "hd", 10)
        self.assertEqual(result, {"hd": hashlib.sha256(b"mix").hexdigest(),
                                  "pictures": hashlib.sha256(b"one\ntwo\n").hexdigest()})
        self.assertEqual(set(self.folder.iterdir()), {self.runner, self.disc})
        self.assertEqual(self.disc.read_bytes(), b"input")

    def test_reject_incomplete_runs_and_foreign_programs(self):
        for sample in (b"", LOG.split(b"cycle target")[0], LOG.replace(b"native C", b"mixed"),
                       LOG + b"ignoring KR_MAPLE_SCRIPT", LOG + b"error=write"):
            with self.subTest(sample=sample), self.assertRaises(ValueError):
                check.signatures(self.folder, sample, "standard")

    def test_scratch_is_external(self):
        (self.folder / ".git").touch()
        with self.assertRaises(ValueError):
            check.scratch_folder(self.folder / "logs")
        self.assertFalse((self.folder / "logs").exists())

    def test_comparison_does_not_rewrite_a_reference(self):
        start = check.REFERENCE.read_bytes()
        prior = json.loads(start)["logos"]
        args = [str(self.runner), str(self.disc), "--case", "logos", "--scratch", str(self.folder)]
        out = io.StringIO()
        with redirect_stdout(out), redirect_stderr(out), patch.object(check, "run_case") as run:
            run.return_value = {"pictures": prior["pictures"]}
            self.assertEqual(check.main(args + ["--audio", "off"]), 0)
            run.return_value = {"pictures": prior["pictures"], "standard": "changed"}
            self.assertEqual(check.main(args), 1)
        self.assertIn("standard differs", out.getvalue())
        self.assertEqual(check.REFERENCE.read_bytes(), start)


if __name__ == "__main__":
    unittest.main()
