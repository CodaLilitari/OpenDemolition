"""Exercise the trace checks with synthetic records. No disc or compiler required."""

from pathlib import Path
import re
import tempfile
import unittest

from tools import check_startup as check


def fixture_files():
    def file(name, fad, sectors, count, objects=0):
        bundles = [dict(offset=2048 * i, size=32 + 4 * i) for i in range(count)]
        return dict(path=name, lba=fad - 150, size=sectors * 2048, bundles=bundles, objects=objects)

    fixtures = [file("/SHELL/SHELL.EXP", 376031, 2010, 5), file("/SHARED/COMMON.EXP", 543784, 15, 15),
                file("/LEVELS/DESERT.EXP", 540414, 1165, 1, 3)]
    for i, stem in enumerate(("HOTH", "NABOO", "DETHSTAR", "DAGOBAH", "MOSEISLY", "YAVIN4", "CLOUDCTY")):
        fixtures.append(file(f"/LEVELS/{stem}.EXP", 500000 + i, 1, 1, 3))
    return {f["path"]: f for f in fixtures}


def loader_trace(case):
    rows = []

    def sample(addr, hit, cycle, pr, r4=0, r5=0, r6=0):
        rows.append(f"args {addr} hit={hit} cycle={cycle} pr={pr} r4={r4:08x} r5={r5:08x} r6={r6:08x} r7=00000000")

    mask, ids = {
        "right2450": (0x8000015D, [0, 2, 3, 4, 6, 8]),
        "right2700": (0x80000257, [0, 1, 2, 4, 6, 9]),
    }.get(case, (0x80000157, [0, 1, 2, 4, 6, 8]))
    for i, address in enumerate((0x8C069020, 0x8C068820, 0x8C0668A0)):
        sample("8c061c80", i + 1, 5 + i, "8c069f92", r5=i, r6=address)
    sample("8c079720", 1, 1, "8c06a370", r4=0x8C0DCA14, r6=0x7FFFFFFF)
    for i, index in enumerate([*range(5), *ids, 0], 1):
        if i == 6:
            sample("8c079720", 2, 55, "8c050798", r4=0x8C0DA6EC, r6=mask)
        if i == 12:
            address = check.arena_checks.LEVEL_PATHS[check.arena_checks.level(case)[0]]
            sample("8c06c620", 1, 115, "8c079b48", r4=address)
        sample("8c0795c0", i, i * 10, "8c06b506" if i == 12 else "8c0797d4", 20 + 4 * index, int(i > 5))
        sample("8c05d580", i, i * 10 + 1, "8c079674")
    for i in range(1, 4):
        sample("8c06bf00", i, 125 + i, "8c06c9e6")
    return rows


def observe(case, log):
    return check.observations(case, log, fixture_files())


def observe_plan(case, log, plan):
    return check.observations(case, log, fixture_files(), plan=plan)


def trace(case):
    target, script = check.CASES[case]
    counts = dict.fromkeys(check.WATCH.split(","), 1)
    counts.update({"8c03507e": 4, "8c060ec0": 8, "8c061c80": 3, "8c01555c": 0,
                   "8c0d35a4": 35, "8c0d7b60": 36, "8c0d7330": 15, "8c0d2098": 16})
    counts.update(dict.fromkeys(("8c052a00", "8c055d40", "8c05bb40", "8c05bbe0", "8c0c0f00", "8c0c0f60"), 0))
    counts.update({"8c079720": 2, "8c06c620": 1, "8c06bf00": 3, "8c0795c0": 12, "8c05d580": 12})
    if case == "right2450":
        counts.update({"8c0d35a4": 38, "8c0d7b60": 38, "8c0d7330": 18, "8c0d2098": 19})
    if case != "desert":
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
            "ta orphans=0 invalid_lists=0 partial=0 reserved=0 nonfinite_xyz=0 short_strips=0 pending=0",
            "ta geometry complete_strips=5 short_one=0 short_two=0 interrupted_strips=0 dropped_vertices=0 "
            "open_vertices=0 triangle_candidates=5 nonfinite_triangles=0 zero_area_xy=0 polygon_vertices=15 repeated_xy=0",
            "ta textures slots=0 secondary=0 bases=0 high=0 linear=0 stride=0 mip=0 vq=0 invalid_dual=0 "
            "formats=0,0,0,0,0,0,0,0"]
    rows.extend(["gdrom: cdda play tracks 12-12 repeat 0 sectors 15321", "gdrom: cdda pause track 12"] * 2)
    track = check.arena_checks.level(case)[1]
    sectors = check.EXPECTED_TOC[track - 1].split()[3]
    rows.extend(loader_trace(case))
    rows.extend(["gdrom: cdda play tracks 4-4 repeat 0 sectors 10576", "gdrom: cdda pause track 4",
                 f"gdrom: cdda play tracks {track}-{track} repeat 0 sectors {sectors}"])
    if case in ("pause", "resume"):
        rows.append("gdrom: cdda pause track 5")
    if case == "resume":
        rows.append("gdrom: cdda resume track 5")
    for i, change in enumerate(script.split(","), 1):
        frame, mask = change.split(":")
        rows.append(f"Maple frame {frame} sampled script entry {i} (0x{mask})")
    for pc, count in counts.items():
        tick, caller = {"8c069020": (1, "8c078d9e"), "8c068820": (2, "8c078d9e"),
                        "8c0668a0": (3, "8c078d9e"), "8c0543e0": (100, "8c050efc"), "8c05bd20": (200, "8c05107e"),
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
        if tick:
            tick += 12_833_332_000
            last += 12_833_332_000
        rows.append(f"watch {pc} hits={count} first={tick} last={last} first_pr={caller} last_pr={caller}")
    # Include out-of-order and overlapping reads without hiding a hole.
    level = list(check.arena_checks.ARENAS).index(case) if case in check.arena_checks.ARENAS else 0
    terrain = [(499999 + level, 1)] if level else [(541414, 165), (540414, 1001)]
    stream = {"frames1": (384294, 15), "right2450": (384912, 20)}.get(case, (384898, 14))
    for fad, count in [(376031, 2010), stream, *terrain, (531565, 17), (543784, 10)]:
        rows.append(f"gdrom: dma fad {fad} count {count}")
    return "\n".join(rows)


class TraceTests(unittest.TestCase):
    def test_matched_controls(self):
        for case in check.LOADED:
            self.assertEqual(observe(case, trace(case))["frame"], 4650)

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
                ("8c0d2098 hits=16", "8c0d2098 hits=15"),
                ("8c0d35a4 hits=35", "8c0d35a4 hits=15"),     # no effect reported its end
                ("8c0d7b60 hits=36", "8c0d7b60 hits=15"),
                ("3850 sampled", "3851 sampled"),
                ("8c075e40 hits=1500", "8c075e40 hits=0"),
                ("first_pr=8c051096", "first_pr=8c05109a"),
                ("first=12833332200", "first=12833332099"),
                ("cycle target", "timeout"),
                ("ta_blocks=100", "ta_blocks=0"),
                ("nonfinite_xyz=0", "nonfinite_xyz=1"),
                ("lists=1,0,0,0,0", "lists=0,0,0,0,0"),
                ("partial=0", "partial=1")]:
            with self.subTest(old=old):
                log = trace("frames")
                self.assertIn(old, log)
                with self.assertRaises(ValueError):
                    observe("frames", log.replace(old, new))

    def test_reject_duplicate_or_malformed_summary_lines(self):
        log = trace("frames")
        headers = ("cycle target", "yuv_textures=", "ta polygons=", "ta orphans=",
                   "ta geometry ", "ta textures ", "watch ")
        for header in headers:
            row = next(s for s in log.splitlines() if s.startswith(header))
            for extra in (row, row + "x"):
                with self.subTest(header=header, extra=extra):
                    with self.assertRaises(ValueError):
                        observe("frames", log + "\nkatana-recomp: " + extra)
        # A real stop line includes the final PR and SR values.
        windows = log.replace("(frame 4650)", "(frame 4650), pr 8c000012 sr 00000001")
        windows = windows.replace("\n", "\r\n")
        self.assertEqual(observe("frames", windows), observe("frames", log))

    def test_reject_contradictory_timestamps(self):
        log = trace("frames")
        for old, new in (("frame 4650", "frame 4651"),
                         ("last=12833332001", "last=12833332000"),
                         ("last=12833332001", "last=16000000000"),
                         ("last_pr=8c078d9e", "last_pr=8c010002"),
                         ("hits=0 first=0", "hits=0 first=1")):
            with self.subTest(old=old, new=new):
                self.assertIn(old, log)
                with self.assertRaises(ValueError):
                    observe("frames", log.replace(old, new, 1))

    def test_store_queues_require_one_complete_summary(self):
        log = "sq pc=8c010080 low=0c100000 high=0c100020 q0=2 q1=1\nsq untracked=0\n"
        for extra in ("sq untracked=1", "sq untracked=0", "sq pc=bad", "sq untracked=0x"):
            with self.subTest(extra=extra):
                with self.assertRaises(ValueError):
                    check.store_queues(log + extra)

    def test_geometry_separates_polygon_vertices(self):
        original = trace("frames")
        mixed = original.replace("vertices=15 strips=5", "vertices=24 strips=5").replace(
            "short_strips=0", "short_strips=2").replace(
            "complete_strips=5 short_one=0 short_two=0", "complete_strips=3 short_one=1 short_two=1").replace(
            "interrupted_strips=0 dropped_vertices=0 open_vertices=0",
            "interrupted_strips=2 dropped_vertices=5 open_vertices=2").replace(
            "zero_area_xy=0 polygon_vertices=15", "zero_area_xy=1 polygon_vertices=21")
        self.assertEqual(check.geometry(mixed)["polygon_vertices"], 21)
        for old, new in (("ta geometry", "old geometry"), ("short_one=1", "short_one=2"),
                         ("vertices=24", "vertices=20"), ("open_vertices=2", "open_vertices=3"),
                         ("interrupted_strips=2", "interrupted_strips=0"),
                         ("interrupted_strips=2", "interrupted_strips=6"),
                         ("triangle_candidates=5", "triangle_candidates=2"),
                         ("repeated_xy=0", "repeated_xy=2"),
                         ("zero_area_xy=1", "zero_area_xy=6"), ("nonfinite_triangles=0", "nonfinite_triangles=1")):
            with self.subTest(old=old):
                self.assertIn(old, mixed)
                with self.assertRaises(ValueError):
                    check.geometry(mixed.replace(old, new))
        with self.assertRaises(ValueError):
            check.geometry(original + "\n" + original)

    def test_texture_probes(self):
        line = "ta probe sampled=5 differing=3 unsupported=1 unavailable=2"
        self.assertEqual(check.texture_probes(line, 8),
                         dict(sampled=5, differing=3, unsupported=1, unavailable=2))
        for log in ("", line + "\n" + line, line.replace("=3", "=6"), line.replace("=2", "=1")):
            with self.assertRaises(ValueError):
                check.texture_probes(log, 8)

    def test_texture_references(self):
        line = ("ta textures slots=4 secondary=1 bases=2 high=1 linear=1 stride=1 mip=2 vq=1 "
                "invalid_dual=0 formats=1,1,0,0,0,1,1,0")
        data = check.texture_references(line, 3)
        self.assertEqual(data["formats"], [1, 1, 0, 0, 0, 1, 1, 0])
        for old, new in (("ta textures", "old textures"), ("secondary=1", "secondary=0"), ("bases=2", "bases=0"),
                         ("bases=2", "bases=5"), ("high=1", "high=5"), ("linear=1", "linear=3"),
                         ("stride=1", "stride=2"), ("mip=2", "mip=4"), ("vq=1", "vq=5"),
                         ("invalid_dual=0", "invalid_dual=3"), ("formats=1", "formats=0"),
                         ("formats=1", "formats=0,1")):
            with self.subTest(old=old):
                with self.assertRaises(ValueError):
                    check.texture_references(line.replace(old, new), 3)

    def test_failure_keeps_the_affected_address(self):
        for error in ("gdrom read failed: fad 540414 count 16", "unresolved jump at 8c000002 to 8c000004"):
            with self.assertRaisesRegex(ValueError, error):
                observe("frames", f"katana-recomp: {error}\n")

    def test_pair_pass_timing(self):
        for case, old, new in [("pause", "last=12833332499", "last=12833332520"),
                               ("resume", "last=12833332720", "last=12833332600"),
                               ("resume", "resume track 5", "pause track 5"),
                               ("resume", "first_pr=8c053af2", "first_pr=8c053af0")]:
            with self.subTest(case=case, new=new):
                with self.assertRaises(ValueError):
                    observe(case, trace(case).replace(old, new))

    def test_resource_selection(self):
        for case, indices in (("frames", [1, 2, 3, 5, 7, 9]), ("right2450", [1, 3, 4, 5, 7, 9]),
                              ("right2700", [1, 2, 3, 5, 7, 10])):
            result = observe(case, trace(case))
            self.assertEqual(result["resources"]["common_bundles"], indices)
        for old, new in [("r6=80000157", "r6=8000015d"), ("r4=00000024", "r4=00000028"),
                         ("r4=8c0da9a8", "r4=8c0da920"), ("8c06bf00 hits=3", "8c06bf00 hits=2"), ("pr=8c079674", "pr=8c07967a"),
                         ("hit=2 cycle=55", "hit=2 cycle=65"), ("args 8c0795c0 hit=7", "missing"),
                         ("543784 count 10", "543784 count 8"), ("r5=00000001", "r5=00000000"),
                         ("531565 count 17", "531565 count 17\ngdrom: dma fad 500000 count 1")]:
            with self.subTest(old=old):
                log = trace("frames")
                self.assertIn(old, log)
                with self.assertRaises(ValueError):
                    observe("frames", log.replace(old, new))

    def test_input_order_and_transfer_kinds(self):
        good = trace("frames")
        data = observe("frames", good.replace("dma fad 540414", "pio fad 540414"))
        self.assertEqual(data["dma_reads"], 5)
        for extra in ("gdrom: pio fad 500000 count 1", "gdrom: pio fad 384294 count 1"):
            with self.assertRaises(ValueError):
                observe("frames", good + "\n" + extra)
        for old, new in [("8c0543e0 hits=1", "8c0543e0 hits=0"),
                         ("8c069020 hits=1 first=12833332001", "8c069020 hits=1 first=12833332003"),
                         ("r6=8c068820", "r6=8c069020"),
                         ("8c06bf00 hits=3 first=12833332010 last=12833332010",
                          "8c06bf00 hits=3 first=12833332010 last=12833332400")]:
            with self.subTest(old=old):
                self.assertIn(old, good)
                with self.assertRaises(ValueError):
                    observe("frames", good.replace(old, new))
        for case in ("pause", "resume"):
            with self.assertRaises(ValueError):
                observe(case, trace(case).replace("8c078900 hits=500", "8c078900 hits=750"))

    def test_native_file_library_log(self):
        """The same run as the native file library logs it: reads it is asked for, and starts of the music."""
        good = trace("frames")
        plays = good.count("gdrom: cdda play tracks ")
        native = re.sub(r"gdrom: dma fad (\d+) count (\d+)", r"files: read fad \1 count \2 -> 8c100000", good)
        idle = "watch 8c03507e hits=0 first=0 last=0 first_pr=00000000 last_pr=00000000"
        native, changed = re.subn(rf"watch 8c03507e hits={plays} first=\d+ last=\d+ first_pr=\w+ last_pr=\w+", idle, native)
        self.assertEqual(changed, 1)
        native = re.sub(r"(gdrom: cdda play tracks (\d+)-(\d+) repeat 0 sectors \d+)",
                        r"\1\nfiles: play tracks \2-\3 repeat 0", native)
        self.assertNotEqual(native, good)
        data, base = observe("frames", native), observe("frames", good)
        self.assertEqual(data["dma_reads"], base["dma_reads"])
        self.assertEqual(data["music"], base["music"])
        unaligned = native.replace("count 2010 -> 8c100000", "count 2010 -> 8c100001 unaligned")
        self.assertEqual(observe("frames", unaligned)["dma_reads"], base["dma_reads"] - 1)
        for old, new in [("files: read fad 384898 count 14", "files: read fad 384898 count 13"),
                         ("files: play tracks 4-4 repeat 0\n", ""),
                         (idle, "watch 8c03507e hits=1 first=5 last=5 first_pr=8c000000 last_pr=8c000000")]:
            with self.subTest(old=old):
                self.assertIn(old, native)
                with self.assertRaises(ValueError):
                    observe("frames", native.replace(old, new))

    def test_scripts_that_follow_the_game(self):
        met = [105, 405, 804, 1873, 2348, 3560, 3859]
        text, plan = check.following("frames", met)
        self.assertEqual(text, "90:0008,96:0000,@8c061640,195:0008,201:0000,@8c05fec0,15:0040,21:0000,75:0004,81:0000,"
                               "@8c069020,196:0004,206:0000,571:0004,581:0000,946:0004,956:0000,"
                               "@8c068820,252:0004,262:0000,@8c0668a0,152:0004,162:0000,527:0004,537:0000,"
                               "@8c06bf00,290:0004,300:0000")
        self.assertEqual(len(plan), len(check.CASES["frames"][1].split(",")))
        self.assertEqual(plan[-1], (6, 300, "0000"))
        # A case that stops early waits for nothing it does not need; one with no script has none.
        self.assertEqual(check.following("retry", [105, 405, None, None, None, None, None])[0],
                         "90:0008,96:0000,@8c061640,195:0008,201:0000,@8c05fec0,75:0004,81:0000")
        self.assertEqual(check.following("logos", [None] * 7), ("", []))
        # A press on the very frame a function is entered belongs to the part before.
        self.assertIn("@8c05fec0,15:0040", check.following("shell", [105, 405, 804, None, None, None, None])[0])
        self.assertIn("315:0040,321:0000,@8c05fec0,60:0004", check.following("shell", [105, 420, 804, None, None, None, None])[0])
        for bad in ([105, 405, 804, 1873, 2348, 3560], [105, 405, 804, 1873, 2348, 3859, 3560],
                    [105, None, 804, 1873, 2348, 3560, 3859], [105, 405, 405, 1873, 2348, 3560, 3859]):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                check.following("frames", bad)

        # The same run with every part begun three frames sooner than on the baseline.
        good = trace("frames")

        def shifted(by):
            begins = [frame + by for frame in met]
            lines = [f"katana-recomp: Maple frame {frame} reached script wait {n} ({pc})"
                     for n, (frame, pc) in enumerate(zip(begins[:6], check.WAITS), 1)]
            origin, log = [0] + begins, good
            for index, (part, frame, mask) in enumerate(plan, 1):
                old = re.search(rf"Maple frame (\d+) sampled script entry {index} \(", log)
                log = log.replace(old[0], f"Maple frame {origin[part] + frame} sampled script entry {index} (")
            return log + "\n" + "\n".join(lines), lines, begins

        moved, waits, late = shifted(-3)
        self.assertEqual(observe_plan("frames", moved, plan)["frame"], 4650)
        with self.assertRaises(ValueError):
            observe_plan("frames", shifted(3)[0], plan)            # the level loop must not begin before its press
        with self.assertRaises(ValueError):
            observe("frames", moved)                               # not the fixed frames
        # A following run may hear another of the same vehicle's four lines, but only one, and not the other vehicle's.
        other = moved.replace("fad 384898 count 14", "fad 384703 count 14")
        self.assertEqual(observe_plan("frames", other, plan)["frame"], 4650)
        for bad in (moved.replace("fad 384898 count 14", "fad 384717 count 14"),
                    moved + "\ngdrom: dma fad 384703 count 14", other.replace("fad 384703 count 14", "fad 384703 count 13")):
            with self.assertRaises(ValueError):
                observe_plan("frames", bad, plan)
        with self.assertRaises(ValueError):
            observe("frames", good.replace("fad 384898 count 14", "fad 384703 count 14"))   # the fixed frames pin the line
        # A following run takes the mask of common bundles from the game, held to the same number of them.
        self.assertIn("r6=80000157", moved)
        for mask, message in (("80000117", "unexpected mask of common bundles"), ("c0000157", "unexpected mask of common bundles"),
                              ("8000015b", "XOBF order or size differs")):
            with self.subTest(mask=mask), self.assertRaisesRegex(ValueError, message):
                observe_plan("frames", moved.replace("r6=80000157", "r6=" + mask), plan)
        with self.assertRaisesRegex(ValueError, "wrong shell or common file mask"):
            observe("frames", good.replace("r6=80000157", "r6=8000015b"))
        with self.assertRaises(ValueError):
            observe_plan("frames", good, plan)                     # no waits met
        for old, new in [(waits[2], ""), (waits[1], waits[1].replace("8c05fec0", "8c069020")),
                         (waits[0], waits[0].replace("wait 1", "wait 2")),
                         (f"Maple frame {late[5] + 290} sampled", f"Maple frame {late[5] + 291} sampled"),
                         (waits[5], waits[5] + "\n" + waits[5])]:
            with self.subTest(old=old):
                self.assertIn(old, moved)
                with self.assertRaises(ValueError):
                    observe_plan("frames", moved.replace(old, new), plan)

        log = "watch 8c061640 hits=1 first=350000000 last=350000000 first_pr=0 last_pr=0\n" \
              "watch 8c05fec0 hits=0 first=0 last=0 first_pr=0 last_pr=0\n" \
              "watch 8c069020 hits=12 first=2680000000 last=2690000000 first_pr=0 last_pr=0\n"
        self.assertEqual(check.waits_met(log), [105, None, 804, None, None, None, None])
        self.assertEqual(check.seed_asked("calls: #1 call 8c0cd4bc cycle=9772294 pr=8c04e7ea r4=0000523a r5=0\n"), "0000523a")
        with self.assertRaises(ValueError):
            check.seed_asked(log)
        self.assertEqual(check.baseline_seed(), "0000523a")
        for case in check.CASES:                                   # the recorded frames build a script for every case
            text, plan = check.following(case)
            self.assertEqual(len(plan), len([c for c in check.CASES[case][1].split(",") if c]))

    def test_multiple_object_passes(self):
        for case in ("cloudcity", "frames"):
            log = trace(case).replace("8c078900 hits=750", "8c078900 hits=780")
            if case == "cloudcity":
                self.assertEqual(observe(case, log)["hits"]["8c078900"], 780)
            else:
                with self.assertRaises(ValueError):
                    observe(case, log)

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
            observe("desert", trace("desert").replace("8c04ee40 hits=0", "8c04ee40 hits=1"))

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
