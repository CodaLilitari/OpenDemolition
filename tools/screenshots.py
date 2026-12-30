#!/usr/bin/env python3
"""Make the README's screenshots from your own play build.

    python -B tools/screenshots.py PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks ../dc-work/screenshots

Each picture is the frame the play build draws for one render request of a scripted
run: the startup cases' controller script (tools/check_startup.py), the arena picked as
in tools/arena_checks.py, then driving from frame 4000 (Up held, one swing right and
one left, the laser in pulses). The two-player picture has a script of its own
(TWO_PLAYERS below), and the one of four players has one from tools/port_runs.py.
Virtual time makes a run repeatable, so the same build and script give the same scene
at the same request; the pixels also depend on the OpenGL driver.
docs/screenshots/README.md says which build and driver made the committed ones.

Writes NAME.ppm for each shot, and NAME.jpg as well when Pillow is installed
(`pip install pillow`). `--around N` also saves the requests N and 2N either side, as
NAME-REQUEST.ppm, for choosing a better moment. On Linux without a display it runs the
build under xvfb-run. Keep the output outside the checkout; copy the pictures you keep
into docs/screenshots/ and say there how they were made.
"""

import argparse
import os
from pathlib import Path
import subprocess
import sys

if __package__:
    from . import arena_checks, check_play, check_startup as check
else:
    import arena_checks
    import check_play
    import check_startup as check

FRAMES = 4900           # long enough for the latest request below in every arena

# Name, case (an arena of tools/arena_checks.py; "frames" is Desert), render request, what it shows.
SHOTS = (
    ("select-arena", "frames", 1600, "Choosing an arena"),
    ("choose-contestant", "frames", 2025, "Choosing a driver and vehicle"),
    ("tatooine", "frames", 3602, "Tatooine: the Swoop targeted"),
    ("hoth", "hoth", 3200, "Hoth"),
    ("death-star", "deathstar", 3300, "The Death Star: a TIE fighter overhead"),
    ("naboo", "naboo", 3150, "Naboo"),
    ("yavin4", "yavin4", 3300, "Yavin 4"),
    ("cloud-city", "cloudcity", 3200, "Cloud City"),
    ("two-players", "two-players", 3872, "Two players: Boba Fett flies for player two while player one waits"),
    ("four-players", "four-players", 3622, "Four players on Hoth"),        # an even one: the lower views come second
)
# The same for a window of another shape (docs/play.md#widescreen), which the native player draws
WIDE = (
    ("tatooine-wide", "frames", 3602, "The same moment on Tatooine in 16:9"),
    ("yavin4-wide", "yavin4", 3321, "Yavin 4 in 16:9"),
    ("four-players-wide", "four-players", 3622, "Four players on Hoth in 16:9"),
)

# The two-player route, with a port letter on each of player two's changes (Katana 2af2a47
# or later). Player one: Start through the logos and title, Yes to going on without a memory
# unit, Down to 2 PLAYER GAMES (which the game offers only with a second controller), then A
# for Battle Versus, the objective, Tatooine and a contestant, and A at 3100 and 3500: the
# second starts the battle, once loading is done. Player two: plugged in from the start
# (B5:0000), A at 2700 for a contestant, then in the battle Up held from 3700, a swing right
# and one left, and the laser twice, while player one waits.
TWO_PLAYERS = ("B5:0000,B2700:0004,B2706:0000,B3700:0010:80800000,B3900:0010:ff800000,B3960:0010:80800000,"
               "B4200:0010:00800000,B4260:0010:80800000,B4500:0010:808000ff,B4512:0010:80800000,"
               "B4540:0010:808000ff,B4552:0010:80800000,B4800:0000,"
               "90:0008,96:0000,300:0008,306:0000,420:0040,426:0000,480:0004,486:0000,1000:0020,1006:0000,"
               "1100:0004,1106:0000,1475:0004,1481:0000,1850:0004,1856:0000,2225:0004,2231:0000,"
               "2600:0004,2606:0000,3100:0004,3106:0000,3500:0004,3506:0000")


def driving():
    """Changes after the level has started: Up from 4000, right at 4200, left at 4420, the right trigger in pulses."""
    def state(frame):
        up = 4000 <= frame < 4700
        x = 0xFF if 4200 <= frame < 4225 else (0x00 if 4420 <= frame < 4445 else 0x80)
        fire = 4100 <= frame < 4650 and (frame - 4100) % 40 < 12
        return (0x0010 if up else 0), x, (0xFF if fire else 0)
    changes, last = [], (0, 0x80, 0)
    for frame in range(3990, 4720):
        now = state(frame)
        if now != last:
            changes.append(f"{frame}:{now[0]:04x}:{now[1]:02x}8000{now[2]:02x}")
            last = now
    return changes


def script(case):
    """The case's controller script, then driving. Needs Katana's stick-and-trigger field (d7e9cde or later)."""
    if case == "two-players":
        return TWO_PLAYERS
    if case == "four-players":
        import port_runs
        return port_runs.together(4, arena=1, seed=640)
    base = dict(arena_checks.arena_scripts(check.LEVEL))[case]
    return ",".join([base, *driving()])


def run(play, boot, tracks, case, wide, requests, scale, wrapper, timeout):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    env.update(KR_MAPLE_SCRIPT=script(case), SDL_AUDIODRIVER="dummy")
    command = [*wrapper, play, boot, "--disc", tracks, "--scale", str(scale), "--unthrottled", "--mute",
               "--frames", str(FRAMES), *(["--aspect", "16:9"] if wide else [])]
    for request, path in sorted(requests.items()):
        command += ["--shot", f"{request}={path}"]
    result = subprocess.run(command, env=env, capture_output=True, text=True, timeout=timeout)
    missing = [path for path in requests.values() if not Path(path).is_file()]
    if result.returncode or missing:
        sys.stderr.write(result.stdout[-2000:] + result.stderr[-2000:])
        raise RuntimeError(f"{case}: the play build exited with status {result.returncode}, "
                           f"{len(missing)} of {len(requests)} pictures missing")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("play", type=Path, help="a play build (Katana's tools/play.py)")
    parser.add_argument("boot", type=Path)
    parser.add_argument("tracks", type=Path)
    parser.add_argument("out", type=Path, help="a folder outside the checkout")
    parser.add_argument("--scale", type=int, default=1, choices=range(1, 9),
                        help="internal resolution (default 1, the console's 640 x 480; with a play build older than "
                             "Katana 68eabec, text above it shows thin lines: see docs/screenshots/README.md)")
    parser.add_argument("--only", nargs="+", metavar="NAME", help="make only these shots")
    parser.add_argument("--around", type=int, default=0, metavar="N", help="also save the requests N and 2N either side")
    parser.add_argument("--timeout", type=int, default=1800, help="seconds per run")
    args = parser.parse_args(argv)
    root = Path(__file__).resolve().parents[1]
    out = args.out.resolve()
    if out == root or root in out.parents:
        parser.error("keep the pictures outside the checkout")
    out.mkdir(parents=True, exist_ok=True)
    shots = [(*s, wide) for wide, some in enumerate((SHOTS, WIDE)) for s in some if not args.only or s[0] in args.only]
    if args.only and len(shots) != len(set(args.only)):
        parser.error("unknown shot name; the names are " + ", ".join(s[0] for s in (*SHOTS, *WIDE)))
    try:
        wrapper = check_play.display_wrapper()
    except ValueError as exc:
        parser.error(str(exc))
    if wrapper and args.scale > 1:
        wrapper[-1] = f"-screen 0 {880 * min(args.scale, 2) * 2}x{500 * min(args.scale, 2) * 2}x24"   # room for the window
    for case, wide in dict.fromkeys((s[1], s[4]) for s in shots):
        requests = {}
        for name, shot_case, request, _, shot_wide in shots:
            if (shot_case, shot_wide) != (case, wide):
                continue
            requests[request] = out / f"{name}.ppm"
            for k in (-2, -1, 1, 2) if args.around else ():
                requests.setdefault(request + k * args.around, out / f"{name}-{request + k * args.around}.ppm")
        print(f"{case}{' in 16:9' if wide else ''}: {len(requests)} pictures", flush=True)
        run(args.play, args.boot, args.tracks, case, wide, requests, args.scale, wrapper, args.timeout)
    try:
        from PIL import Image
    except ImportError:
        print("Pillow is not installed: the pictures are PPM only")
        return 0
    for name, _, _, caption, _ in shots:
        Image.open(out / f"{name}.ppm").convert("RGB").save(out / f"{name}.jpg", quality=88, subsampling=0)
        print(f"{name}.jpg  {caption}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
