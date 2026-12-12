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

    def test_no_response_or_wrong_timing(self):
        bad = self.paths["drive"]
        for points in (self.paths["frames"], bad[:-1], bad[149:150] + bad[1:],
                       bad[:450] + self.paths["frames"][450:451] + bad[451:]):
            with self.assertRaises(ValueError):
                motion.compare({**self.paths, "drive": points})
