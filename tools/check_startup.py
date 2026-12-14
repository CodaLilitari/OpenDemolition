#!/usr/bin/env python3
"""Run deterministic headless checks against a local US V1.001 build and tracks."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


if __package__:
    from . import arena_checks, motion
else:
    import arena_checks, motion


ROOT = Path(__file__).resolve().parents[1]
FRAME_CYCLES = 200_000_000 // 60  # KR_FRAME_CYCLES in kr/kr.h
WATCH = ("8c061640,8c060ec0,8c05fec0,8c06a340,8c061c80,8c069020,8c068820,8c0668a0,8c07f840,8c01555c,8c0d0ce6,"
         "8c0d35a4,8c0d7b60,8c0d7330,8c0d2098,8c0543e0,8c05bd20,8c04ee40,8c078900,8c075e40,"
         "8c052a00,8c05bb40,8c05bbe0,8c0c0f00,8c0c0f60,8c055d40,8c03507e," + arena_checks.WATCH)
START = "90:0008,96:0000,300:0008,306:0000"
LEFT = START + ",420:0040,426:0000,480:0004,486:0000"
EARLY = LEFT + "".join(f",{frame}:0004,{frame + 10}:0000" for frame in range(1000, 2875, 375))
CONFIRM = EARLY + ",2875:0004,2885:0000"
LEVEL = CONFIRM + ",3850:0004,3860:0000"
PAUSE = LEVEL + ",4320:0008,4330:0000"
LOADED = ("desert", "pause", "resume", *arena_checks.ARENAS, *arena_checks.VARIANTS, "drive", "steer")
CASES = {
    "logos": (6_000_000_000, ""),
    "retry": (2_600_000_000, START + ",480:0004,486:0000"),
    "shell": (10_500_000_000, LEFT),
    "select": (10_500_000_000, CONFIRM),
    "select1": (10_500_000_000, EARLY + ",2905:0004,2915:0000"),
    "desert": (15_500_000_000, CONFIRM),
    "frames": (15_500_000_000, LEVEL),
    "pause": (15_500_000_000, PAUSE),
    "resume": (15_500_000_000, PAUSE + ",4550:0008,4560:0000"),
}
STARTUP = tuple(CASES)
for name, script in arena_checks.arena_scripts(LEVEL):
    CASES[name] = (15_500_000_000, script)
CASES["frames1"] = (15_500_000_000, CASES["select1"][1] + ",3850:0004,3860:0000")
for frame in (2450, 2700):
    CASES[f"right{frame}"] = (15_500_000_000, arena_checks.script(LEVEL, [frame]))

CASES["drive"] = (15_500_000_000, LEVEL + ",4000:0010,4350:0000")
CASES["steer"] = (15_500_000_000, LEVEL + ",4000:0090,4350:0000")

# Scripts that follow the game. The cases above press buttons on fixed frames, which
# only suits a build with the baseline's timing. In a following script every change is
# counted from the frame the game enters one of these functions (Katana's
# KR_MAPLE_SCRIPT: `@address` begins a part), by as many frames as it came after that
# on the baseline. So on the baseline it is the same run, and on a build that loads
# faster or slower the presses still meet the screens they were meant for.
WAITS = (
    "8c061640",   # the title screen
    "8c05fec0",   # the memory-unit prompt
    "8c069020",   # the shell's first screen
    "8c068820",   # its second: the arena
    "8c0668a0",   # its third: the vehicle
    "8c06bf00",   # the first object pass of a loaded level
    "8c05bd20",   # the gate into the level loop
)
WAIT_FRAMES = ROOT / "data/script-waits-us-v1.001.json"
# The game seeds its random numbers at start-up from the console's timer, so a build
# that starts up in another time draws other numbers. A build with native/swd_seed.c
# takes the seed from SWD_SEED; a following run gives it the baseline's.
SEED_FUNCTION = "8c0cd4bc"


def baseline_seed():
    return json.loads(WAIT_FRAMES.read_text(encoding="utf-8"))["seed"]


def seed_asked(log):
    """The seed the game asked for in a run with KR_CALLS on the seeding function."""
    found = re.findall(rf"^calls: #1 call {SEED_FUNCTION} cycle=\d+ pr=[0-9a-f]{{8}} r4=([0-9a-f]{{8}})", log, re.M)
    if len(found) != 1:
        raise ValueError("expected one call of the seeding function")
    return found[0]


def following(case, met=None):
    """The case's script as one that follows the game, and for each change its part and frame within it.

    `met` is the frame at which the baseline first enters each of WAITS in this case
    (None for one it never enters); by default the recorded ones."""
    script = CASES[case][1]
    if not script:
        return "", []
    if met is None:
        met = json.loads(WAIT_FRAMES.read_text(encoding="utf-8"))["cases"][case]
    reached = [frame for frame in met if frame is not None]
    if len(met) != len(WAITS) or reached != sorted(set(reached)) or None in met[:len(reached)]:
        raise ValueError("the recorded frames must be one per wait, increasing, with the unreached last")
    plan, used = [], 0
    for change in script.split(","):
        frame, mask = change.split(":")
        part = sum(start < int(frame) for start in reached)
        if plan and int(mask, 16) == 0:
            part = plan[-1][0]                    # a release stays with its press
        plan.append((part, int(frame) - (reached[part - 1] if part else 0), mask))
        used = max(used, part)
    text = []
    for part in range(used + 1):
        if part:
            text.append("@" + WAITS[part - 1])
        text.extend(f"{frame}:{mask}" for p, frame, mask in plan if p == part)
    return ",".join(text), plan


def waits_met(log):
    """When each of WAITS was first entered, by the watches: None for one that was not."""
    rows = dict(re.findall(r"watch ([0-9a-f]{8}) hits=[1-9]\d* first=(\d+) ", log))
    return [int(rows[pc]) // FRAME_CYCLES if pc in rows else None for pc in WAITS]


# The selection voice lines of the two vehicles the cases choose, four each: frame address
# and sectors, from data/disc-files-us-v1.001.tsv. The game draws one of the four at random.
STREAMS = {"WVSH001": (384294, 15), "WVSH002": (384487, 18), "WVSH003": (384703, 14), "WVSH004": (384898, 14),
           "BFSH001": (384309, 15), "BFSH002": (384505, 22), "BFSH003": (384717, 14), "BFSH004": (384912, 20)}
DATA_TRACKS = {
    "track01.iso": "b5f4ef317f89b02c35a3e9616a8664e5be3dff5f855e7aa77fc3629c69ae3965",
    "track03.iso": "5e57efcdb549cf09ae3c2f6b5af1cb78d8f7056a30f67eb6e2f6c8458e287be4",
    "track15.iso": "069fd840d23b35c89322d2027f781d2ecf141a5edd922ec878643c479142dd52",
}


# Require the same FAD mapping and file names used by the reference runs.
EXPECTED_TOC = """1 data 0 756 track01.iso
2 audio 756 44244 -
3 data 45000 164763 track03.iso
4 audio 209763 10576 -
5 audio 220339 17148 -
6 audio 237487 14759 -
7 audio 252246 13372 -
8 audio 265618 15276 -
9 audio 280894 18635 -
10 audio 299529 18051 -
11 audio 317580 16524 -
12 audio 334104 15321 -
13 audio 349425 12743 -
14 audio 362168 13311 -
15 data 375479 173671 track15.iso""".splitlines()


def verify_toc(path):
    lines = path.read_text(encoding="ascii").split("\n")
    if any(len(line) > 500 or "\0" in line for line in lines):
        raise ValueError("invalid disc.toc line")
    records = [" ".join(line.split()) for line in lines
               if line.strip() and not line.startswith("#")]
    if records != EXPECTED_TOC:
        raise ValueError("disc.toc differs from the US V1.001 track layout")


def verify_hash(path, expected):
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    if digest.hexdigest() != expected:
        raise ValueError(f"{path.name} does not match the tested US V1.001 input")


def verify_inputs(boot, tracks):
    builds = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"]
    verify_hash(boot, builds[0]["boot_file"]["sha256"])
    verify_toc(tracks / "disc.toc")
    for name, sha in DATA_TRACKS.items():
        verify_hash(tracks / name, sha)


def trace_rows(log, prefix, pattern):
    """Require every line with this prefix to match the complete record format."""
    lines = re.findall(r"^(?:katana-recomp: )?" + re.escape(prefix) + r"([^\n]*)", log, re.MULTILINE)
    rows = []
    for line in lines:
        match = re.fullmatch(pattern, line.removesuffix("\r"))
        if not match:
            raise ValueError(f"malformed {prefix.rstrip(' =')} record")
        rows.append(match)
    return rows


def summary_row(log, prefix, pattern):
    rows = trace_rows(log, prefix, pattern)
    if len(rows) != 1:
        raise ValueError(f"expected one {prefix.rstrip(' =')} summary, rebuild with the pinned Katana runtime")
    return rows[0]


def texture_references(log, headers):
    names = ("slots", "secondary", "bases", "high", "linear", "stride", "mip", "vq", "invalid_dual")
    pattern = " ".join(name + r"=(\d+)" for name in names)
    row = summary_row(log, "ta textures ", pattern + r" formats=" + ",".join([r"(\d+)"] * 8))
    values = list(map(int, row.groups()))
    fields = dict(zip(names, values))
    formats = values[len(names):]
    slots = fields["slots"]
    if (fields["secondary"] + fields["invalid_dual"] > headers or slots != headers + fields["secondary"]
            or sum(formats) != slots):
        raise ValueError("inconsistent texture header or format counts")
    if (bool(fields["bases"]) != bool(slots) or fields["bases"] > min(slots, 1 << 21)
            or fields["high"] > slots or fields["vq"] > slots or fields["stride"] > fields["linear"]
            or fields["linear"] + fields["mip"] > slots or fields["linear"] > slots - formats[5] - formats[6]):
        raise ValueError("inconsistent texture address or layout counts")
    return dict(**fields, formats=formats)


def geometry(log):
    summary = summary_row(log, "ta polygons=", r"(\d+) sprites=(\d+) modifiers=(\d+) textured=(\d+) "
                          r"vertices=(\d+) strips=(\d+) lists=(\d+),(\d+),(\d+),(\d+),(\d+)")
    issues = summary_row(log, "ta orphans=", r"(\d+) invalid_lists=(\d+) partial=(\d+) reserved=(\d+) "
                         r"nonfinite_xyz=(\d+) short_strips=(\d+) pending=([01])")
    counts = list(map(int, summary.groups()))
    warnings = list(map(int, issues.groups()))
    if not counts[0] or not counts[4] or not any(counts[6:]):
        raise ValueError("expected polygon, vertex and nonempty list activity")
    if any(warnings[:-2]):
        raise ValueError(f"invalid parameter framing or nonfinite polygon positions: {issues[0]}")
    names = ("complete_strips", "short_one", "short_two", "interrupted_strips", "dropped_vertices",
             "open_vertices", "triangle_candidates", "nonfinite_triangles", "zero_area_xy", "polygon_vertices",
             "repeated_xy")
    row = summary_row(log, "ta geometry ", " ".join(name + r"=(\d+)" for name in names))
    g = dict(zip(names, map(int, row.groups())))
    short = g["short_one"] + g["short_two"]
    if short != warnings[-2] or short + g["complete_strips"] != counts[5]:
        raise ValueError("inconsistent polygon strip counts")
    dropped = g["dropped_vertices"]
    if dropped < g["interrupted_strips"] or (dropped and not g["interrupted_strips"]):
        raise ValueError("inconsistent interrupted strip counts")
    triangles = g["triangle_candidates"]
    if triangles < g["complete_strips"] or (triangles and not g["complete_strips"]):
        raise ValueError("inconsistent completed strip counts")
    if g["nonfinite_triangles"] or not g["repeated_xy"] <= g["zero_area_xy"] <= triangles:
        raise ValueError("invalid triangle diagnostics")
    expected = (triangles + 2 * g["complete_strips"] + g["short_one"] + 2 * g["short_two"]
                + dropped + g["open_vertices"])
    if expected != g["polygon_vertices"] or expected > counts[4]:
        raise ValueError("inconsistent polygon vertex counts")
    return dict(polygons=counts[0], sprites=counts[1], modifiers=counts[2], textured=counts[3],
                vertices=counts[4], strips=counts[5], lists=counts[6:], short_strips=short, pending=warnings[-1],
                textures=texture_references(log, counts[3]), **g)


def check_music(case, log, hits):
    events = []
    lengths = {row.split()[0]: row.split()[3] for row in EXPECTED_TOC if " audio " in row}
    for line in log.splitlines():
        if not line.startswith("gdrom: cdda "):
            continue
        play = re.fullmatch(r"gdrom: cdda play tracks (\d+)-(\d+) repeat 0 sectors (\d+)", line)
        change = re.fullmatch(r"gdrom: cdda (pause|resume) track (\d+)", line)
        if play and play[1] == play[2] and play[3] == lengths.get(play[1]):
            events.append(("play", play[1]))
        elif change:
            events.append(change.groups())
        else:
            raise ValueError("unexpected CD audio range, duration or state")
    expected = []
    if case != "logos":
        expected.append(("play", "12"))
    if case not in ("logos", "retry"):
        expected.extend([("pause", "12"), ("play", "12"), ("pause", "12"), ("play", "4")])
    if case in ("select", "select1", *LOADED):
        expected.append(("pause", "4"))
    if case in LOADED:
        expected.append(("play", str(arena_checks.level(case)[1])))
    if case in ("pause", "resume"):
        expected.append(("pause", "5"))
    if case == "resume":
        expected.append(("resume", "5"))
    # Each start is also seen where it is asked for: at the file library's drive layer on
    # the baseline, and in the native file library's own log where that has replaced it.
    asked = hits["8c03507e"] + len(re.findall(r"^files: play tracks \d+-\d+ repeat \d+$", log, re.M))
    if events != expected or asked != sum(action == "play" for action, _ in events):
        raise ValueError("unexpected CD audio requests or drive transitions")
    return [f"{action} {number}" for action, number in events]


def check_pause(case, hits, trace):
    frames, pairs, menu = (hits[pc] for pc in ("8c04ee40", "8c078900", "8c052a00"))
    enter = hits["8c0c0f00"], hits["8c05bb40"]
    leave = hits["8c05bbe0"], hits["8c0c0f60"]
    if case not in ("pause", "resume"):
        if menu or hits["8c055d40"] or any(enter + leave):
            raise ValueError("unexpected pause without Start")
        # Cloud City's inner loop can run several passes in one frame.
        if ((case != "cloudcity" and abs(frames - pairs) > 1) or pairs < frames - 1 or
                trace["8c078900"][2:] != ("8c04efa4", "8c04efa4") or
                not trace["8c04ee40"][0] < trace["8c078900"][0]):
            raise ValueError("unexpected object pass count or caller")
        return
    if (enter != (1, 1) or menu < 100 or menu != hits["8c055d40"] or
            abs(frames - pairs - menu) > 4 or
            trace["8c052a00"][2:] != ("8c0502b0", "8c0502b0") or
            trace["8c0c0f00"][2] != "8c052afa" or trace["8c05bb40"][2] != "8c052b00" or
            not (trace["8c078900"][0] < trace["8c052a00"][0] < trace["8c0c0f00"][0]
                 < trace["8c05bb40"][0] < trace["8c052a00"][1])):
        raise ValueError("missing pause entry or menu loop")
    if case == "pause":
        if any(leave) or trace["8c078900"][1] >= trace["8c052a00"][0]:
            raise ValueError("expected the pair pass to remain suspended")
    elif (leave != (1, 1) or trace["8c05bbe0"][2] != "8c053aec" or trace["8c0c0f60"][2] != "8c053af2" or
          not trace["8c052a00"][1] < trace["8c05bbe0"][0] < trace["8c0c0f60"][0] < trace["8c078900"][1]):
        raise ValueError("expected ordered resume and renewed pair passes")


def check_errors(log):
    failure = re.search(r"gdrom read failed(?:: fad [0-9]+ count [0-9]+)?|"
                        r"unresolved jump(?: at [0-9a-f]{8} to [0-9a-f]{8})?", log)
    if failure:
        raise ValueError(failure[0])


def sampled(case, log):
    """Where each change of the case's fixed-frame script really fell in a run, by its fixed frame."""
    presses = re.findall(r"Maple frame (\d+) sampled script entry \d+ \(0x[0-9A-F]+\)", log)
    fixed = [change.split(":")[0] for change in CASES[case][1].split(",") if change]
    return {int(frame): int(actual) for frame, actual in zip(fixed, presses)}


def observations(case, log, files=None, plan=None):
    """`plan` is following(case)[1] when the run used the script that follows the game."""
    check_errors(log)
    target, script = CASES[case]
    stop = summary_row(log, "cycle target at virtual cycle ",
                       r"(\d+) \(frame (\d+)\)(?:, pr [0-9a-f]{8} sr [0-9a-f]{8})?")
    cycles, stop_frame = int(stop[1]), int(stop[2])
    if cycles < target or stop_frame != cycles // FRAME_CYCLES:
        raise ValueError("inconsistent cycle target or virtual frame")
    metrics = summary_row(log, "yuv_textures=", r"(\d+) ta_blocks=(\d+) render_requests=(\d+)")
    yuv, blocks, renders = map(int, metrics.groups())
    watches = trace_rows(log, "watch ", r"([0-9a-f]{8}) hits=(\d+) first=(\d+) last=(\d+) "
                         r"first_pr=([0-9a-f]{8}) last_pr=([0-9a-f]{8})")
    hits, trace = {}, {}
    for row in watches:
        pc, count, first, last, start_pr, end_pr = row.groups()
        count, first, last = int(count), int(first), int(last)
        if pc in hits:
            raise ValueError(f"duplicate watch {pc}")
        if (first > last or last > cycles or
                (count == 0 and (first or last or start_pr != "00000000" or end_pr != "00000000")) or
                (count == 1 and (first != last or start_pr != end_pr))):
            raise ValueError(f"inconsistent watch times or return addresses for {pc}")
        hits[pc] = count
        trace[pc] = first, last, start_pr, end_pr
    if set(hits) != set(WATCH.split(",")):
        raise ValueError("watch set differs from the requested one")
    presses = re.findall(r"Maple frame (\d+) sampled script entry (\d+) \(0x([0-9A-F]+)\)", log)
    expected = [change.split(":") for change in script.split(",") if change]
    if plan is None:
        samples = [(frame, str(index), mask) for index, (frame, mask) in enumerate(expected, 1)]
    else:
        # Each part begins where the log says the game entered its function, and that
        # must be the functions asked for, in order, each exactly once.
        begun = re.findall(r"Maple frame (\d+) reached script wait (\d+) \(([0-9a-f]{8})\)", log)
        parts = max((part for part, _, _ in plan), default=0)
        if [(n, pc) for _, n, pc in begun] != [(str(n), WAITS[n - 1]) for n in range(1, parts + 1)]:
            raise ValueError("the script did not meet the functions it waits for, in order")
        origin = [0] + [int(frame) for frame, _, _ in begun]
        samples = [(str(origin[part] + frame), str(index), mask)
                   for index, (part, frame, mask) in enumerate(plan, 1)]
    if presses != samples:
        raise ValueError("the controller did not sample the expected button changes")
    pressed = sampled(case, log)
    # The baseline's drive logs each transfer; the native file library logs each read it
    # is asked for, and marks the ones the baseline would have made without DMA.
    transfers = re.findall(r"gdrom: (dma|pio) fad (\d+) count (\d+)", log)
    transfers += [("pio" if rest else "dma", a, n)
                  for a, n, rest in re.findall(r"files: read fad (\d+) count (\d+) -> [0-9a-f]{8}( unaligned)?", log)]
    reads = [(int(a), int(n)) for _, a, n in transfers]
    dma = sum(kind == "dma" for kind, _, _ in transfers)

    def covers(first, sectors):
        end = first
        for fad, count in sorted(reads):
            if fad <= end:
                end = max(end, fad + count)
        return end >= first + sectors

    if not blocks or not renders or not yuv or not hits["8c0d0ce6"] or hits["8c01555c"]:
        raise ValueError("expected movie, cursor and graphics activity without a decoder error")
    key = {"select1": "WVSH001", "frames1": "WVSH001", "right2450": "BFSH004"}.get(case, "WVSH004")
    if plan is not None:
        # Which of the vehicle's four lines is drawn depends on how many frames the shell's
        # screens took, so a build that loads in another time may draw another. A following
        # run accepts whichever one line of the right vehicle was read, and still no other.
        heard = [name for name, (start, length) in STREAMS.items()
                 if any(a < start + length and a + n > start for a, n in reads)]
        if len(heard) == 1 and heard[0][:2] == key[:2]:
            key = heard[0]
    stream = STREAMS[key]
    if case == "logos":
        # LBA + 150, sector count rounded up from the manifest.
        if yuv < 800 or not all(covers(f, n) for f, n in ((532002, 2308), (378074, 3335), (381409, 1489))):
            raise ValueError("incomplete logo reads or too few YUV conversions")
    else:
        scans = 2 if case == "retry" else 1
        if (hits["8c061640"], hits["8c060ec0"], hits["8c05fec0"]) != (1, 8 * scans, scans):
            raise ValueError("unexpected title or memory-unit prompt path")
        if case == "retry":
            if hits["8c06a340"] or hits["8c061c80"]:
                raise ValueError("retry unexpectedly entered the shell")
        else:
            if hits["8c06a340"] != 1 or not covers(376031, 2010):
                raise ValueError("missing shell entry or incomplete shell container")
            screens = tuple(bool(hits[pc]) for pc in ("8c069020", "8c068820", "8c0668a0"))
            if case == "shell" and (hits["8c061c80"] != 1 or screens != (True, False, False)):
                raise ValueError("unexpected shell transition without further input")
            if case in ("select", "select1", *LOADED) and (
                    hits["8c061c80"] != 3 or not all(screens) or not covers(*stream) or
                    not trace["8c069020"][0] < trace["8c068820"][0] < trace["8c0668a0"][0]):
                raise ValueError("incomplete shell path or selection stream")
    if case in ("select", "select1", *LOADED):
        for other, (start, length) in STREAMS.items():
            if other != key and any(a < start + length and a + n > start for a, n in reads):
                raise ValueError("unexpected read from the other selection stream")
        interrupts, drained, served, armed = (hits[pc] for pc in ("8c0d35a4", "8c0d7b60", "8c0d7330", "8c0d2098"))
        callbacks = 18 if case == "right2450" else 15
        # The voice stream asks for an event per half buffer and is served once for each.
        # Effects report their own ends through the same interrupt and ring, so those two
        # counts are higher, by a number the reference summary pins for each case.
        drawn = key != {"select1": "WVSH001", "frames1": "WVSH001", "right2450": "BFSH004"}.get(case, "WVSH004")
        if drawn:
            # Another of the vehicle's lines is another length, so another number of half buffers.
            callbacks = served if served >= 10 else -1
        if (served, armed) != (callbacks, callbacks + 1) or interrupts <= callbacks or drained <= callbacks:
            raise ValueError("unexpected audio interrupt, callback or rearm count")
    if case in LOADED:
        if not covers(531565, 17):
            raise ValueError("incomplete game font reads")
        if (not hits["8c0543e0"] or trace["8c0543e0"][3] != "8c050efc" or
                not trace["8c06bf00"][1] < trace["8c0543e0"][1]):
            raise ValueError("missing post-load input service after object processing")
        gate, frame_calls, pairs = (hits[pc] for pc in ("8c05bd20", "8c04ee40", "8c078900"))
        if case == "desert":
            if gate or frame_calls or pairs or hits["8c075e40"] or trace["8c0543e0"][3] != "8c050efc":
                raise ValueError("expected to wait for input after loading")
        else:
            if gate != 1 or frame_calls < 700 or pairs < 1 or hits["8c075e40"] < pairs:
                raise ValueError("missing repeated frame or object-pair passes")
            if (trace["8c05bd20"][2] != "8c05107e" or
                    trace["8c05bd20"][0] < pressed[3850] * FRAME_CYCLES or
                    trace["8c04ee40"][2:] != ("8c051096", "8c051096") or
                    not trace["8c0543e0"][1] < trace["8c05bd20"][0] < trace["8c04ee40"][0]):
                raise ValueError("unexpected caller or ordering at the post-load input gate")
            check_pause(case, hits, trace)
    music = check_music(case, log, hits)
    extra = {}
    if case in LOADED:
        if files is None:
            raise ValueError("missing verified EXP layouts")
        extra["resources"] = arena_checks.check(case, log, hits, files, reads, follow=plan is not None)
    return dict(cycles=cycles, frame=stop_frame, yuv=yuv, ta_blocks=blocks,
                render_requests=renders, dma_reads=dma, hits=hits, ta=geometry(log), music=music, **extra)


def store_queues(log):
    """Summarize store-queue flushes without retaining command data."""
    if summary_row(log, "sq untracked=", r"\d+")[0] != "0":
        raise ValueError("incomplete store-queue trace")
    rows = trace_rows(log, "sq pc=", r"([0-9a-f]{8}) low=([0-9a-f]{8}) high=([0-9a-f]{8}) q0=(\d+) q1=(\d+)")
    if not rows:
        raise ValueError("empty store-queue trace")
    windows = {}
    seen = set()
    for row in rows:
        pc, low, high, q0, q1 = row.groups()
        start, end = int(low, 16), int(high, 16)
        base = start & 0xFF800000
        key = pc, base
        if (key in seen or start > end or (start | end) & 31 or end - base >= 0x800000 or
                pc == "00000000" or not (int(q0) + int(q1))):
            raise ValueError("invalid store-queue site")
        seen.add(key)
        window = windows.setdefault(f"{base:08x}", dict(low=low, high=high, q0=0, q1=0, sites=0))
        window["low"] = min(window["low"], low)
        window["high"] = max(window["high"], high)
        window["q0"] += int(q0)
        window["q1"] += int(q1)
        window["sites"] += 1
    return dict(windows=windows, instructions=len({pc for pc, _ in seen}))


def texture_probes(log, slots):
    row = summary_row(log, "ta probe ", r"sampled=(\d+) differing=(\d+) unsupported=(\d+) unavailable=(\d+)")
    sampled, differing, unsupported, unavailable = map(int, row.groups())
    if sampled + unsupported + unavailable != slots or differing > sampled:
        raise ValueError("inconsistent texture probe counts")
    return dict(sampled=sampled, differing=differing, unsupported=unsupported, unavailable=unavailable)


def execute_case(case, runner, boot, tracks, timeout, queues=False, files=None, paths=None, probes=False,
                 *, preview_request=None, follow=False, record=False):
    """Use the same inputs, time budget and evidence checks with or without a preview."""
    target, script = CASES[case]
    plan = seed = None
    if follow:
        script, plan = following(case)
        seed = baseline_seed()
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    env.update(KR_DISC=str(tracks), KR_TIMEOUT=str(timeout), KR_ABORT_ON_MENU="1",
               KR_CYCLES=str(target), KR_WATCH=WATCH, KR_LOG_GDROM="1", KR_LOG_FILES="1")
    if case in LOADED:
        env["KR_WATCH_ARGS"] = "16"
        if files is None:
            files = arena_checks.layout(tracks / "track15.iso")
    if case in motion.CASES:
        env["KR_WATCH_VEC"] = motion.VECTORS
    if queues:
        env["KR_LOG_SQ"] = "1"
    if probes:
        env["KR_TEX_PROBE"] = "1"
    if script:
        env["KR_MAPLE_SCRIPT"] = script
    if seed:
        env["SWD_SEED"] = seed
    if record:
        env.update(KR_CALLS=SEED_FUNCTION, KR_CALLS_LIMIT="1")
    if preview_request is not None:
        env.update(KR_PREVIEW_REQUEST=str(preview_request), KR_PREVIEW_RGB="1")
    with tempfile.TemporaryDirectory(prefix="swd-test-") as tmp:
        result = subprocess.run([runner, boot], env=env, cwd=tmp, timeout=timeout + 10,
                                stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT if preview_request is None else subprocess.PIPE)
    trace = result.stdout if preview_request is None else result.stderr
    log = trace.decode("utf-8", errors="replace")
    if result.returncode:
        check_errors(log)
        detail = [line for line in log.splitlines() if line.startswith("katana-recomp:")
                  and "watch " not in line]
        problem = [line for line in detail if line.startswith("katana-recomp: preview ")]
        raise ValueError(f"runner exited {result.returncode}. " + " ".join(problem or detail[-5:]))
    # A build that can be given a seed says which it used. The baseline cannot, and needs none.
    used = re.findall(r"^swd: random seed ([0-9a-f]{8}) ", log, re.M)
    if seed and used and used != [seed]:
        raise ValueError("the run did not start from the baseline's random seed")
    data = observations(case, log, files) if plan is None else observations(case, log, files, plan=plan)
    if case in motion.CASES:
        points = motion.samples(log, data["hits"][motion.ENTRY], anywhere=follow)
        data["motion"] = motion.summary(points)
        if paths is not None:
            paths[case] = points
            # The two cases with an input hold it over the same frames; remember where.
            held = sampled(case, log)
            if motion.HELD[0] in held:
                paths["held"] = (held[motion.HELD[0]], held[motion.HELD[1]])
            if all(n in paths for n in motion.CASES):
                data["comparisons"] = motion.compare(paths, paths["held"] if follow else motion.HELD)
    if queues:
        data["sq"] = store_queues(log)
    if probes:
        data["probes"] = texture_probes(log, data["ta"]["textures"]["slots"])
    return data, log, result.stdout


def run_case(case, runner, boot, tracks, timeout, queues=False, files=None, paths=None, probes=False, follow=False):
    return execute_case(case, runner, boot, tracks, timeout, queues, files, paths, probes, follow=follow)[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runner", type=Path, help="trusted local Katana trace executable built from this boot file")
    parser.add_argument("boot", type=Path, help="local US V1.001 boot executable")
    parser.add_argument("tracks", type=Path, help="track directory produced by dcdisc.py tracks")
    parser.add_argument("--queues", action="store_true", help="also summarize store-queue address windows")
    parser.add_argument("--texture-probes", action="store_true",
                        help="sample three positions per texture reference and report aggregate counts")
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--case", choices=CASES, help="run a single case")
    selection.add_argument("--suite", choices=("startup", "arenas", "motion", "all"), default="startup",
                           help="run nine startup cases (default), eight arenas, motion controls, or all cases")
    parser.add_argument("--timeout", type=int, default=60, help="diagnostic seconds per case (default 60)")
    scripts = parser.add_mutually_exclusive_group()
    scripts.add_argument("--follow", action="store_true",
                         help="press buttons by the screens the game reaches, not on fixed frames "
                              "(the same run on the baseline; needed for a build with other timing)")
    scripts.add_argument("--record-waits", action="store_true",
                         help="with the fixed-frame scripts on the baseline, print the frames --follow counts from "
                              "and the random seed the game started from, as the content of "
                              "data/script-waits-us-v1.001.json")
    args = parser.parse_args()
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    case = "inputs"
    try:
        verify_inputs(args.boot, args.tracks)
        suites = {"startup": STARTUP, "arenas": arena_checks.ARENAS, "motion": motion.CASES, "all": CASES}
        paths = {}
        cases = [args.case] if args.case else suites[args.suite]
        files = arena_checks.layout(args.tracks / "track15.iso") if any(n in LOADED for n in cases) else None
        recorded, seeds = {}, set()
        for case in cases:
            if args.record_waits:
                log = execute_case(case, args.runner.resolve(strict=True), args.boot.resolve(), args.tracks.resolve(),
                                   args.timeout, files=files, record=True)[1]
                recorded[case] = waits_met(log)
                seeds.add(seed_asked(log))
                following(case, recorded[case])            # refuses frames a script cannot be built on
                continue
            data = run_case(case, args.runner.resolve(strict=True), args.boot.resolve(),
                            args.tracks.resolve(), args.timeout, args.queues, files, paths, probes=args.texture_probes,
                            follow=args.follow)
            print(json.dumps(dict(case=case, **data), sort_keys=True), flush=True)
        if args.record_waits:
            if len(seeds) != 1:
                raise ValueError("the cases did not all start from one random seed")
            print(json.dumps(dict(waits=WAITS, seed=seeds.pop(), cases=recorded), indent=1))
    except (OSError, ValueError, subprocess.TimeoutExpired) as exc:
        print(f"{case} failed. {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
