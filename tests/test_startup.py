"""Exercise the trace checks with synthetic records. No disc or compiler required."""

from pathlib import Path
import tempfile
import unittest

from tools import check_startup as check


def trace(case):
    target, script = check.CASES[case]
    counts = dict.fromkeys(check.WATCH.split(","), 1)
    counts.update({"8c03507e": 4, "8c060ec0": 8, "8c061c80": 3, "8c01555c": 0,
                   "8c0d35a4": 15, "8c0d7b60": 15, "8c0d7330": 15, "8c0d2098": 16})
    counts.update(dict.fromkeys(("8c052a00", "8c055d40", "8c05bb40", "8c05bbe0", "8c0c0f00", "8c0c0f60"), 0))
    if case in ("frames", "pause", "resume"):
        counts.update({"8c04ee40": 750, "8c078900": 750, "8c075e40": 1500})
    else:
        counts.update(dict.fromkeys(("8c05bd20", "8c04ee40", "8c078900", "8c075e40"), 0))
    if case in ("pause", "resume"):
        counts.update({"8c052a00": 250, "8c055d40": 250, "8c05bb40": 1, "8c0c0f00": 1, "8c078900": 500})
    if case == "resume":
        counts.update({"8c05bbe0": 1, "8c0c0f60": 1})
    rows = [f"cycle target at virtual cycle {target} (frame 4650)",
            "yuv_textures=18 ta_blocks=100 render_requests=1",
            "ta polygons=5 sprites=0 modifiers=0 textured=0 vertices=15 strips=5 lists=1,0,0,0,0",
            "ta orphans=0 invalid_lists=0 partial=0 reserved=0 nonfinite_xyz=0 short_strips=0 pending=0"]
    rows.extend(["gdrom: cdda play tracks 12-12 repeat 0 sectors 15321", "gdrom: cdda pause track 12"] * 2)
    rows.extend(["gdrom: cdda play tracks 4-4 repeat 0 sectors 10576", "gdrom: cdda pause track 4",
                 "gdrom: cdda play tracks 5-5 repeat 0 sectors 17148"])
    if case in ("pause", "resume"):
        rows.append("gdrom: cdda pause track 5")
    if case == "resume":
        rows.append("gdrom: cdda resume track 5")
    for i, change in enumerate(script.split(","), 1):
        frame, mask = change.split(":")
        rows.append(f"Maple frame {frame} sampled script entry {i} (0x{mask})")
    for pc, count in counts.items():
        tick, caller = {"8c0543e0": (100, "8c050efc"), "8c05bd20": (200, "8c05107e"),
                        "8c04ee40": (300, "8c051096"), "8c078900": (310, "8c04efa4"),
                        "8c052a00": (500, "8c0502b0"), "8c0c0f00": (501, "8c052afa"),
                        "8c05bb40": (502, "8c052b00"), "8c05bbe0": (620, "8c053aec"),
                        "8c0c0f60": (630, "8c053af2")}.get(pc, (10, "8c010000"))
        if not count:
            tick, caller = 0, "00000000"
        last = tick
        if pc == "8c052a00" and count:
            last = 600
        if pc == "8c078900" and count:
            last = 499 if case == "pause" else 720
        rows.append(f"watch {pc} hits={count} first={tick} last={last} first_pr={caller} last_pr={caller}")
    # Include out-of-order and overlapping reads without hiding a hole.
    for fad, count in [(376031, 2010), (384898, 14), (541414, 165), (540414, 1001), (531565, 17)]:
        rows.append(f"gdrom: dma fad {fad} count {count}")
    return "\n".join(rows)


class TraceTests(unittest.TestCase):
    def test_matched_controls(self):
        for case in check.LOADED:
            self.assertEqual(check.observations(case, trace(case))["frame"], 4650)

    def test_reject_incomplete_or_unrelated_activity(self):
        for old, new in [
                ("384898 count 14", "384898 count 13"),
                ("8c03507e hits=4", "8c03507e hits=5"),
                ("play tracks 4-4", "play tracks 3-3"),
                ("play tracks 5-5", "play tracks 5-6"),
                ("repeat 0", "repeat 1"),
                ("sectors 15321", "sectors 15320"),
                ("384898 count 14", "384898 count 14\ngdrom: dma fad 384294 count 1"),
                ("540414 count 1001", "540414 count 999"),
                ("8c0d7330 hits=15", "8c0d7330 hits=14"),
                ("3850 sampled", "3851 sampled"),
                ("8c075e40 hits=1500", "8c075e40 hits=0"),
                ("first_pr=8c051096", "first_pr=8c05109a"),
                ("first=200", "first=99"),
                ("cycle target", "timeout"),
                ("ta_blocks=100", "ta_blocks=0"),
                ("nonfinite_xyz=0", "nonfinite_xyz=1"),
                ("lists=1,0,0,0,0", "lists=0,0,0,0,0"),
                ("partial=0", "partial=1")]:
            with self.subTest(old=old):
                log = trace("frames")
                self.assertIn(old, log)
                with self.assertRaises(ValueError):
                    check.observations("frames", log.replace(old, new))

    def test_failure_keeps_the_affected_address(self):
        for error in ("gdrom read failed: fad 540414 count 16", "unresolved jump at 8c000002 to 8c000004"):
            with self.assertRaisesRegex(ValueError, error):
                check.observations("frames", f"katana-recomp: {error}\n")

    def test_pair_pass_timing(self):
        for case, old, new in [("pause", "last=499", "last=520"),
                               ("resume", "last=720", "last=600"),
                               ("resume", "resume track 5", "pause track 5"),
                               ("resume", "first_pr=8c053af2", "first_pr=8c053af0")]:
            with self.subTest(case=case, new=new):
                with self.assertRaises(ValueError):
                    check.observations(case, trace(case).replace(old, new))

    def test_store_queue_windows(self):
        rows = ("sq pc=8c010080 low=0c100000 high=0c100020 q0=2 q1=1\n"
                "sq pc=8c010090 low=0c200000 high=0c200000 q0=1 q1=0\n"
                "sq pc=8c010080 low=10000000 high=10000020 q0=3 q1=3\n")
        complete = rows + "sq untracked=0\n"
        data = check.store_queues(complete)
        self.assertEqual(data["instructions"], 2)
        self.assertEqual(data["windows"]["0c000000"],
                         dict(low="0c100000", high="0c200000", q0=3, q1=1, sites=2))
        for broken in (rows, rows + complete, complete.replace("untracked=0", "untracked=1"),
                       complete.replace("0c100020", "0c800000"), complete.replace("10000020", "10000021")):
            with self.assertRaises(ValueError):
                check.store_queues(broken)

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
