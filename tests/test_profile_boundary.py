"""Disc-free checks for tools/profile_boundary.py."""

from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import profile_boundary  # noqa: E402


class Profile(unittest.TestCase):
    def test_output_must_be_outside_checkouts(self):
        with self.assertRaises(ValueError):
            profile_boundary.outside_checkout(profile_boundary.check.ROOT / "profile")
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "repo" / ".git").mkdir(parents=True)
            with self.assertRaises(ValueError):
                profile_boundary.outside_checkout(Path(tmp) / "repo" / "out")
            self.assertEqual(profile_boundary.outside_checkout(Path(tmp) / "out"), (Path(tmp) / "out").resolve())

    def test_environment_profiles_the_game_range_and_drops_inherited_settings(self):
        with mock.patch.dict("os.environ", {"KR_WATCH": "8c010000", "kr_capture": "1", "HOME": "/h"}, clear=True):
            env = profile_boundary.environment("steer", Path("/tracks"), 30)
        self.assertEqual(env["KR_BOUNDARY"], "8c04d740:8c0c13d0")
        self.assertEqual(env["KR_CYCLES"], str(profile_boundary.check.CASES["steer"][0]))
        self.assertEqual(env["KR_MAPLE_SCRIPT"], profile_boundary.check.CASES["steer"][1])
        self.assertEqual((env["KR_DISC"], env["KR_TIMEOUT"], env["HOME"]), (str(Path("/tracks")), "30", "/h"))
        self.assertNotIn("KR_WATCH", env)
        self.assertNotIn("kr_capture", env)

    def test_recorded_table_matches_the_static_list_format(self):
        root = profile_boundary.check.ROOT
        lines = (root / "data/boundary-profile-us-v1.001.tsv").read_text(encoding="utf-8").splitlines()
        self.assertEqual(lines[0].split("\t")[:5], ["kind", "address", "name", "runs", "calls"])
        kinds = [line.split("\t")[0] for line in lines[1:]]
        self.assertEqual((kinds.count("call"), kinds.count("callback"), kinds.count("direct")), (185, 6, 30))
        self.assertTrue(profile_boundary.STATIC.is_file() and profile_boundary.NAMES.is_file())


if __name__ == "__main__":
    unittest.main()
