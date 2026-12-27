"""Exercise the actual source manifest and the two local build modes without disc data."""

from contextlib import redirect_stderr
import hashlib
import io
import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import swd_build as build
import swd_bundle_play as wrapper


class Programs(unittest.TestCase):
    def test_data_descriptor_matches_the_disc_manifest(self):
        desc = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"][0]["boot_file"]
        source = (ROOT / "native/swd_program.c").read_text(encoding="utf-8")
        self.assertIn(f"kr_boot_base = {desc['load_address']}u", source)
        self.assertIn(f"kr_boot_bytes = {desc['size']}u", source)
        array = source.split("kr_boot_sha256[32] = {", 1)[1].split("}", 1)[0]
        self.assertEqual("".join(re.findall(r"0x([a-f0-9]{2})", array)), desc["sha256"])

    def test_no_disc_command_and_no_wait_sites(self):
        for option, tool in (([], "play.py"), (["--headless"], "headless.py")):
            with self.subTest(tool=tool), tempfile.TemporaryDirectory() as tmp, \
                    patch.object(build.subprocess, "run") as run:
                run.return_value.returncode = 0
                self.assertEqual(build.main(["--scratch", tmp, *option]), 0)
                run.assert_called_once()
                cmd = list(map(str, run.call_args.args[0]))
                self.assertEqual(Path(cmd[2]).name, tool)
                self.assertEqual(cmd[3], "--standalone")
                self.assertNotIn("--waits", cmd)
                self.assertEqual(cmd[cmd.index("-j") + 1], "1")
                self.assertFalse(any(x.lower().endswith((".chd", ".gdi", ".bin")) for x in cmd))
                units = [Path(cmd[i + 1]) for i, s in enumerate(cmd) if s == "--native"]
                self.assertEqual(set(units), set((ROOT / "port").glob("*.c")) |
                                 {ROOT / "native" / name for name in ("swd_program.c", "swd_online.c", "swd_pad.c")})
                self.assertEqual(len(units), len(set(units)))

    def test_reference_needs_exact_local_data_and_has_no_overrides(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp)
            (source / "data").mkdir()
            f = source / "original.bin"
            f.write_bytes(b"synthetic")
            desc = {"sha256": hashlib.sha256(f.read_bytes()).hexdigest(), "size": f.stat().st_size}
            (source / "data/known-files.json").write_text(json.dumps({"builds": [{"boot_file": desc}]}))
            with patch.object(build, "ROOT", source), patch.object(build.subprocess, "run") as run, \
                    tempfile.TemporaryDirectory() as work:
                run.return_value.returncode = 0
                args = ["--scratch", work, "--reference", str(f)]
                self.assertEqual(build.main(args), 0)
                cmd = list(map(str, run.call_args.args[0]))
                self.assertEqual(Path(cmd[3]), f.resolve())
                self.assertIn("OpenDemolition Reference", cmd)
                self.assertTrue({"--standalone", "--native", "--overrides", "--waits"}.isdisjoint(cmd))
                self.assertEqual(wrapper.build_args(cmd[3:], ROOT), cmd[3:])
                f.write_bytes(b"wronggame")
                with redirect_stderr(io.StringIO()):
                    self.assertEqual(build.main(args), 1)
                run.assert_called_once()

    def test_old_installer_uses_the_native_program_in_new_bundles(self):
        common = ["--name", "OpenDemolition", "--disc-name", build.DISC]
        old = ["example.bin", "--waits", str(ROOT / "native/waits-us-v1.001.txt"),
               "--define", "KR_FRAME_CLOCK", "--define", "KR_PATIENCE=KR_CPU_HZ"] + common
        expected = list(map(str, build.program_args(ROOT)))
        defaults = ["--allow-warnings", "-j", "1"] + (["--gui"] if sys.platform == "win32" else [])
        for request in (old, ["example.bin"] + common):
            args = wrapper.build_args(request, ROOT)
            self.assertCountEqual(args, expected + common + defaults)
            self.assertEqual(wrapper.build_args(args, ROOT), args)
        explicit = old + ["--jobs=2", "--gui"]
        self.assertCountEqual(wrapper.build_args(explicit, ROOT),
                              expected + common + ["--jobs=2", "--gui", "--allow-warnings"])
        # Preserve the strict warning policy of a direct standalone build.
        self.assertEqual(wrapper.build_args(expected + common, ROOT), expected + common)

    def test_refuses_scratch_inside_a_worktree(self):
        with tempfile.TemporaryDirectory() as tmp, redirect_stderr(io.StringIO()):
            (Path(tmp) / ".git").touch()
            child = Path(tmp) / "builds"
            self.assertEqual(build.main(["--scratch", str(child)]), 1)
            self.assertFalse(child.exists())


if __name__ == "__main__":
    unittest.main()
