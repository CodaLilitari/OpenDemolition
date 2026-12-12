"""Check request, controller and position clocks with synthetic evidence only."""

from contextlib import redirect_stderr, redirect_stdout
import io
import json
from pathlib import Path
from unittest.mock import patch
import unittest

from tools import check_response as response


class ResponseTests(unittest.TestCase):
    def test_schedule_boundaries(self):
        ticks = response.check.FRAME_CYCLES
        for name, held in zip(response.CASES, ("0000", "0010", "0090")):
            with self.subTest(case=name):
                samples = [response.scheduled_mask(name, t)
                           for t in (4000*ticks-1, 4000*ticks, 4350*ticks-1, 4350*ticks)]
                self.assertEqual(samples, ["0000", held, held, "0000"])

    def test_visit_brackets_are_per_run(self):
        ticks = response.check.FRAME_CYCLES
        now = 4000*ticks
        samples = [(now-1,), (now+1,), (now+ticks*3,)]
        for q, cycle, expected in ((1, now-1, 1), (2, now, 1), (3, now+1, 2),
                                   (4, now+10, 2), (5, now+ticks*3, 3)):
            fields = dict(request=q, cycle=cycle, rgb_sha256="a"*64)
            info = response.observation("drive", fields, samples)
            self.assertEqual(info["frame"], cycle // ticks)
            self.assertEqual(info["visit"], expected)
            self.assertEqual(info["sample_cycle"], samples[expected-1][0])
            self.assertEqual(info["next_cycle"], samples[expected][0] if expected < 3 else None)
        with self.assertRaises(ValueError):
            response.observation("drive", {"cycle": 1}, samples)

    def test_pixels_count_once(self):
        a = bytes.fromhex("000000 112233 ffffff")
        b = bytes.fromhex("ffee00 112233 000000")
        self.assertEqual(response.changed_pixels(a, b), 2)
        self.assertEqual(response.changed_pixels(a, a), 0)
        for other in (a[:-1], a + bytes(3)):
            with self.assertRaises(ValueError):
                response.changed_pixels(a, other)

    def test_different_cycles_same_visit(self):
        images, paths = {}, {}
        black = bytes(640 * 480 * 3)
        for i, case in enumerate(response.CASES):
            fields = dict(request=3135, cycle=200+i, width=640, height=480, rgb_sha256="b"*64)
            images[case] = (fields, black)
            paths[case] = [(100+i, (3*i, 4*i, 0, 0, i, 0), bytes([i])), (300+i,)]
        row = response.compare(3135, images, paths)
        self.assertEqual(row["visit"], 1)
        self.assertEqual(row["pairs"]["frames_drive"],
                         dict(pixels=0, words_differ=True, vehicle=5, camera=1))
        images["steer"][0]["cycle"] = 302
        with self.assertRaisesRegex(ValueError, "different frames or visits"):
            response.compare(3135, images, paths)
        # Same visit ordinal in every run, but only steer crossed a frame boundary.
        for case in response.CASES:
            paths[case] = paths[case][:1]
        images["steer"][0]["cycle"] = response.check.FRAME_CYCLES
        with self.assertRaisesRegex(ValueError, "different frames or visits"):
            response.compare(3135, images, paths)
        images["steer"][0]["cycle"] = 202
        images["steer"][0]["width"] = 1
        with self.assertRaisesRegex(ValueError, "unexpected capture"):
            response.compare(3135, images, paths)

    def test_report_needs_all_requests_and_exact_counters(self):
        rows = [dict(request=q, counters=[1, 2]) for q in response.REQUESTS]
        refs = {str(r["request"]): response.compare_runs.digest(r) for r in rows}
        response.verify(rows, refs)
        for bad in (rows[:-1], rows[::-1], [rows[0]] * len(rows)):
            with self.assertRaises(ValueError):
                response.verify(bad, refs)
        rows[-1]["counters"].reverse()
        with self.assertRaisesRegex(ValueError, "differs at request 3785"):
            response.verify(rows, refs)

    def test_cli_rejects_a_mismatch_before_printing(self):
        dummy = [str(Path(__file__))] * 3
        bad = [dict(request=q) for q in response.REQUESTS]
        stdout = io.StringIO()
        with patch.object(response, "measure", return_value=bad), redirect_stdout(stdout), redirect_stderr(io.StringIO()):
            self.assertEqual(response.main(dummy), 1)
        self.assertEqual(stdout.getvalue(), "")

    def test_pinned_window(self):
        refs = json.loads(response.REFERENCE.read_text())
        self.assertEqual(list(map(int, refs)), list(response.REQUESTS))
        self.assertEqual(response.REQUESTS[:12], tuple(range(3135, 3147)))
        self.assertEqual(len(set(refs.values())), 16)
        for digest in refs.values():
            self.assertRegex(digest, r"^[0-9a-f]{64}$")
