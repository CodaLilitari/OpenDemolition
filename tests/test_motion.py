"""Exercise vector decoding and comparisons with deterministic synthetic samples."""

import struct
import unittest

from tools import motion


def vectors(kind):
    rows = []
    for i in range(792):
        cycle = (3858 + i) * motion.FRAME
        x = 1.0 if i < 149 else float(kind * 10)
        for slot, address in enumerate(("8c6e7010", "8c20bfa4")):
            word = struct.pack(">f", x + slot).hex()
            rows.append(f"vec {slot} pc=8c07f840 hit={i+1} cycle={cycle} pr=8c05034e address={address} "
                        f"words={word},00000000,00000000")
    return "\n".join(rows)


class MotionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.paths = {case: motion.samples(vectors(i), 792) for i, case in enumerate(motion.CASES)}

    def test_matching_prefix_and_divergence(self):
        comparison = motion.compare(self.paths)
        self.assertEqual(comparison["drive_steer"], dict(first_hit=150, held=[10, 10], final=[10, 10]))
        self.assertEqual(motion.summary(self.paths["steer"])["final"], [20, 0, 0, 21, 0, 0])

    def test_bad_provenance_and_words(self):
        valid = vectors(1)
        for old, new in [("hit=123 ", "hit=122 "), ("pr=8c05034e", "pr=8c05034c"),
                         ("8c6e7010", "8c6e7014"), ("3f800000", "7fc00000"),
                         ("vec 1", "vec 0"), ("words=", "unavailable")]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                motion.samples(valid.replace(old, new, 1), 792)
        with self.assertRaises(ValueError):
            motion.samples(valid, 793)

    def test_the_car_wherever_it_is(self):
        """A run on another timing lays memory out differently: the car's object may be anywhere, but in one place."""
        moved = vectors(1).replace("8c6e7010", "8c6f1a50")
        with self.assertRaises(ValueError):
            motion.samples(moved, 792)                                  # the baseline's place is required by default
        points = motion.samples(moved, 792, anywhere=True)
        self.assertEqual(points, motion.samples(vectors(1), 792))
        self.assertEqual(motion.samples(vectors(1), 792, anywhere=True), points)
        there = "hit=400 cycle=" + str((3858 + 399) * motion.FRAME) + " pr=8c05034e address=8c6f1a"
        self.assertIn(there + "50", moved)
        for bad in (moved.replace("address=8c6f1a50", "address=8c6f1a60", 1),      # the first visit somewhere else
                    moved.replace(there + "50", there + "60"),                      # or a later one
                    vectors(1).replace("8c6e7010", "8c20bfa4"), vectors(1).replace("8c6e7010", "0c6e7010"),
                    vectors(1).replace("8c6e7010", "8c6e7011")):
            with self.subTest(), self.assertRaises(ValueError):
                motion.samples(bad, 792, anywhere=True)

    def test_input_frames_from_the_run(self):
        """The input's frames come from where a following script really pressed."""
        self.assertEqual(motion.compare(self.paths, (4000, 4350)), motion.compare(self.paths))
        self.assertEqual(motion.compare(self.paths, (3990, 4340))["drive_steer"]["first_hit"], 150)
        for held in ((4008, 4350), (3987, 4350), (4000, 4307), (4000, 4651)):
            with self.subTest(held=held), self.assertRaises(ValueError):
                motion.compare(self.paths, held)

    def test_no_response_or_wrong_timing(self):
        bad = self.paths["drive"]
        for points in (self.paths["frames"], bad[:-1], bad[149:150] + bad[1:],
                       bad[:450] + self.paths["frames"][450:451] + bad[451:]):
            with self.assertRaises(ValueError):
                motion.compare({**self.paths, "drive": points})
