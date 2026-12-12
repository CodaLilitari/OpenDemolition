"""Exercise preview evidence and the case wrapper without any disc inputs."""

from contextlib import redirect_stderr, redirect_stdout
import io
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from tools import check_preview as preview
from tools import check_startup as startup
from tools.compare_runs import digest


class PreviewTests(unittest.TestCase):
    def setUp(self):
        self.data = {"render_requests": 9, "cycles": 100}
        self.image = {"request": 9, "cycle": 98, "rgb_sha256": "a" * 64}
        self.ref = dict(request=9, metadata_sha256=digest(self.image), rgb_sha256=self.image["rgb_sha256"])
        self.summary = {"frames": digest(dict(case="frames", **self.data))}

    def compare(self, **changes):
        return preview.verify("frames", self.data, {**self.image, **changes}, self.ref, self.summary)

    def test_reference(self):
        entries = preview.read_reference()
        self.assertEqual(entries.keys(), startup.CASES.keys())
        self.assertEqual(entries["frames"]["request"], 3785)
        self.assertEqual(len(set(entries[n]["rgb_sha256"] for n in startup.arena_checks.ARENAS)), 8)
        self.assertEqual(len(set(entries[n]["rgb_sha256"] for n in startup.motion.CASES)), 3)
        self.assertNotEqual(entries["pause"]["rgb_sha256"], entries["resume"]["rgb_sha256"])

    def test_bad_reference(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "reference.json"
            reference = preview.read_reference()
            for change in ({"request": True}, {"request": 0}, {"request": "123"},
                           {"rgb_sha256": "a"}, {"metadata_sha256": "Z" * 64}, {"extra": 1}):
                bad = {**reference, "frames": {**reference["frames"], **change}}
                path.write_text(json.dumps(bad), encoding="utf-8")
                with self.subTest(change=change), self.assertRaises(ValueError):
                    preview.read_reference(path)
            for raw in ('{"frames":{}, "frames":{}}', "{}", "[]"):
                path.write_text(raw, encoding="utf-8")
                with self.assertRaises(ValueError):
                    preview.read_reference(path)

    def test_preview_evidence(self):
        self.assertEqual(self.compare(), "match")
        self.assertEqual(self.compare(request=8, rgb_sha256="b"*64), "custom")
        for change in ({"cycle": 101}, {"cycle": 99}, {"request": 10}, {"rgb_sha256": "b"*64}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.compare(**change)
        self.data["cycles"] += 1
        with self.assertRaisesRegex(ValueError, "ordinary run"):
            self.compare(request=8)

    def test_solo_and_full_motion(self):
        self.ref["solo_summary_sha256"] = digest(dict(case="steer", **self.data))
        suite = dict(self.data, comparisons={"synthetic": 1})
        expected = {"steer": digest(dict(case="steer", **suite))}
        for solo, data in ((True, self.data), (False, suite)):
            self.assertEqual(preview.verify("steer", data, self.image, self.ref, expected, solo=solo), "match")
            with self.assertRaises(ValueError):
                preview.verify("steer", data, self.image, self.ref, expected, solo=not solo)

    def test_case_process(self):
        args = ("logos", Path("runner"), Path("boot"), Path("tracks"), 10)
        result = subprocess.CompletedProcess([], 0, b"\xff\x00\n", b"trace\r\n")
        inherited = {"KR_PREVIEW_REQUEST": "17", "KR_PREVIEW_RGB": "1", "KR_WATCH_VEC": "leak"}
        with patch.dict(os.environ, inherited), patch.object(startup, "observations", return_value={}) as observe, \
                patch.object(startup.subprocess, "run", return_value=result) as run:
            _, log, payload = startup.execute_case(*args, preview_request=5)
            self.assertEqual((log, payload), ("trace\r\n", result.stdout))
            observe.assert_called_with("logos", "trace\r\n", None)
            settings = run.call_args.kwargs
            self.assertEqual(settings["stderr"], subprocess.PIPE)
            self.assertEqual(settings["env"]["KR_PREVIEW_REQUEST"], "5")
            self.assertEqual(settings["env"]["KR_PREVIEW_RGB"], "1")
            self.assertNotIn("KR_WATCH_VEC", settings["env"])
            startup.run_case(*args)
            plain = run.call_args.kwargs
            self.assertEqual(plain["stderr"], subprocess.STDOUT)
            self.assertEqual({k: v for k, v in settings["env"].items() if not k.startswith("KR_PREVIEW")},
                             plain["env"])
            result.returncode = 4
            result.stderr = b"katana-recomp: preview request=5 error=no_match\n"
            with self.assertRaisesRegex(ValueError, "error=no_match"):
                startup.execute_case(*args, preview_request=5)

    def test_report_contains_only_inert_embedded_data(self):
        sample = [{"case": "</script><img src=x>", "rgb_sha256": "3"*64, "png": "abc"}]
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "frames.html"
            with self.assertRaises(ValueError):
                preview.save_gallery(path, [])
            self.assertFalse(path.exists())
            preview.save_gallery(path, sample)
            html = path.read_text(encoding="utf-8")
            self.assertIn("default-src 'none'", html)
            self.assertNotIn("<img src=x>", html)
            self.assertNotIn(str(path), html)
            self.assertNotIn("__VERIFIED_FRAMES__", html)
            data = html.split('id="records">', 1)[1].split("</script>", 1)[0]
            self.assertEqual(json.loads(data), sample)
            with self.assertRaises(FileExistsError):
                preview.save_gallery(path, sample)

    def test_failed_suite_does_not_publish_partial_gallery(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(startup, "verify_inputs"), \
                patch.object(startup.arena_checks, "layout"), patch.object(startup, "execute_case") as run, \
                patch.object(preview, "load_tool") as load, patch.object(preview, "verify", return_value="match"), \
                redirect_stderr(io.StringIO()), redirect_stdout(io.StringIO()):
            output = Path(tmp) / "test.html"
            load.return_value.destination.return_value = output
            load.return_value.decode.return_value = self.image, bytes(3)
            load.return_value.png_bytes.return_value = b"test"
            run.side_effect = [(self.data, "", b"x"), ValueError("failed case")]
            self.assertEqual(preview.main([tmp, tmp, tmp, "--suite", "motion", "--gallery", str(output)]), 1)
            self.assertEqual(run.call_count, 2)
            self.assertFalse(output.exists())

    def test_invalid_requests_before_launch(self):
        args = ["runner", "boot", "tracks"]
        with patch.object(startup.subprocess, "run") as run, redirect_stderr(io.StringIO()):
            for extra in (["--suite", "motion", "--request", "1"], ["--suite", "all", "--output", "file.png"],
                          ["--request", "0"], ["--case", "steer", "--suite", "startup"], ["--timeout", "0"],
                          ["--case", "frames", "--gallery", "x.html"]):
                with self.subTest(extra=extra), self.assertRaises(SystemExit):
                    preview.main(args + extra)
            self.assertEqual(preview.main(args + ["--request", "3786"]), 1)
            run.assert_not_called()


if __name__ == "__main__":
    unittest.main()
