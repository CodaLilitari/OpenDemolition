"""Disc-free checks for tools/check_play.py: image parsing and the comparison rule."""

import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_play  # noqa: E402


class Frames(unittest.TestCase):
    def test_read_ppm(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "frame.ppm"
            # A pixel byte equal to a newline must not split the header from the data.
            pixels = bytes([10, 20, 30, 10, 10, 10])
            path.write_bytes(b"P6\n2 1\n255\n" + pixels)
            self.assertEqual(check_play.read_ppm(path), (2, 1, pixels))
            path.write_bytes(b"P6\n2 1\n255\n" + pixels[:-1])
            with self.assertRaises(ValueError):
                check_play.read_ppm(path)
            path.write_bytes(b"P5\n2 1\n255\n" + pixels)
            with self.assertRaises(ValueError):
                check_play.read_ppm(path)

    def test_compare_counts_each_pixel_once(self):
        expected = bytes([0, 0, 0, 100, 100, 100, 200, 200, 200, 50, 50, 50])
        actual = bytes([0, 0, 0, 100, 108, 100, 200, 200, 209, 60, 40, 50])
        identical, close, beyond = check_play.compare(expected, actual)
        self.assertEqual(identical, 0.25)      # the first pixel only
        self.assertEqual(close, 0.5)           # a difference of exactly 8 is within tolerance
        self.assertEqual(beyond, 2)            # 9 in one channel, and 10 in two channels of one pixel

    def test_identical_images(self):
        image = bytes(range(30))
        self.assertEqual(check_play.compare(image, image), (1.0, 1.0, 0))


class Display(unittest.TestCase):
    def test_wrapper(self):
        if os.name == "nt" or sys.platform == "darwin":
            self.assertEqual(check_play.display_wrapper(), [])
            return
        with mock.patch.dict(os.environ, {"DISPLAY": ":0"}):
            self.assertEqual(check_play.display_wrapper(), [])
        with mock.patch.dict(os.environ, clear=True), mock.patch("shutil.which", return_value=None):
            with self.assertRaises(ValueError):
                check_play.display_wrapper()
        with mock.patch.dict(os.environ, clear=True), mock.patch("shutil.which", return_value="/usr/bin/xvfb-run"):
            self.assertEqual(check_play.display_wrapper()[0], "xvfb-run")


if __name__ == "__main__":
    unittest.main()
