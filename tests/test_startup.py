"""Exercise the trace checks with synthetic records. No disc or compiler required."""

from pathlib import Path
import tempfile
import unittest

from tools import check_startup as check


def trace(case):
    target, script = check.CASES[case]
    counts = dict.fromkeys(check.WATCH.split(","), 1)
    counts.update({"8c060ec0": 8, "8c061c80": 3, "8c01555c": 0,
                   "8c0d35a4": 15, "8c0d7b60": 15, "8c0d7330": 15, "8c0d2098": 16})
    if case == "frames":
        counts.update({"8c04ee40": 750, "8c078900": 750, "8c075e40": 1500})
    else:
        counts.update(dict.fromkeys(("8c05bd20", "8c04ee40", "8c078900", "8c075e40"), 0))
    rows = [f"cycle target at virtual cycle {target} (frame 4650)",
            "yuv_textures=18 ta_blocks=1 render_requests=1"]
    for i, change in enumerate(script.split(","), 1):
        frame, mask = change.split(":")
        rows.append(f"Maple frame {frame} sampled script entry {i} (0x{mask})")
    for pc, count in counts.items():
        tick, caller = {"8c0543e0": (100, "8c050efc"), "8c05bd20": (200, "8c05107e"),
                        "8c04ee40": (300, "8c051096")}.get(pc, (10, "8c010000"))
        if not count:
            tick, caller = 0, "00000000"
        rows.append(f"watch {pc} hits={count} first={tick} last={tick} first_pr={caller} last_pr={caller}")
    # Include out-of-order and overlapping reads without hiding a hole.
    for fad, count in [(376031, 2010), (384294, 15), (541414, 165), (540414, 1001), (531565, 17)]:
        rows.append(f"gdrom: dma fad {fad} count {count}")
    return "\n".join(rows)


class TraceTests(unittest.TestCase):
    def test_matched_controls(self):
        for case in ("desert", "frames"):
            self.assertEqual(check.observations(case, trace(case))["frame"], 4650)

    def test_reject_incomplete_or_unrelated_activity(self):
        for old, new in [
                ("384294 count 15", "384294 count 14"),
                ("540414 count 1001", "540414 count 999"),
                ("8c0d7330 hits=15", "8c0d7330 hits=14"),
                ("3850 sampled", "3851 sampled"),
                ("8c075e40 hits=1500", "8c075e40 hits=0"),
                ("first_pr=8c051096", "first_pr=8c05109a"),
                ("first=200", "first=99"),
                ("cycle target", "timeout"),
                ("ta_blocks=1", "ta_blocks=0")]:
            with self.subTest(old=old):
                log = trace("frames")
                self.assertIn(old, log)
                with self.assertRaises(ValueError):
                    check.observations("frames", log.replace(old, new))

    def test_control_must_wait(self):
        with self.assertRaisesRegex(ValueError, "wait for input"):
            check.observations("desert", trace("desert").replace("8c04ee40 hits=0", "8c04ee40 hits=1"))

    def test_toc_comments_allowed_but_mapping_must_match(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "disc.toc"
            text = "# comment\n" + "\n".join(check.EXPECTED_TOC) + "\n"
            path.write_text(text, encoding="ascii")
            check.verify_toc(path)
            for wrong in (text.replace("track03.iso", "track01.iso"), text.replace("45000", "45001"),
                          "#" * 510 + text):
                path.write_text(wrong, encoding="ascii")
                with self.assertRaisesRegex(ValueError, "disc.toc"):
                    check.verify_toc(path)
