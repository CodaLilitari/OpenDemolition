#!/usr/bin/env python3
"""Write the textures Demolition draws, from scripted runs through the menus and all eight
arenas, to one folder: the start of a texture pack (docs/play.md#texture-packs).

    python -B tools/dump_textures.py PATH_TO/kr_play BOOT TRACKS FOLDER [--case NAME ...]

Each case is one of the arena cases in tools/check_startup.py (docs/arenas.md), its
controller script followed by a drive around the arena: forward turning right, forward,
forward turning left, forward. kr_play runs with --dump-textures FOLDER, so every texture
the run draws is written once, with FOLDER/textures.tsv listing how each is drawn, and a
run adds only what earlier ones did not see. The folder holds the game's art: keep it out
of the repository.

    --case NAME     just these cases (repeatable; default: all eight arenas, then the three
                    selection controls, which pick other characters)
    --frames N      vertical blanks a run lasts (default 6,700: about 47 seconds of driving)
    --scale N       the renderer's scale (default 1; it does not change the textures)

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""
import argparse
import os
import re
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_startup  # noqa: E402

ARENAS = ["frames", "hoth", "naboo", "deathstar", "dagobah", "moseisley", "yavin4", "cloudcity"]
CONTROLS = ["right2450", "right2700", "frames1"]
TOUR = "4000:0090,4600:0010,5200:0050,5800:0010,6600:0000"     # Up drives, Left and Right steer


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], allow_abbrev=False,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("play", type=Path)
    parser.add_argument("boot", type=Path)
    parser.add_argument("tracks", type=Path)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--case", action="append", choices=ARENAS + CONTROLS)
    parser.add_argument("--frames", type=int, default=6700)
    parser.add_argument("--scale", type=int, default=1)
    args = parser.parse_args(argv)

    cases = args.case or ARENAS + CONTROLS
    env = dict(os.environ, SWD_INSTANT_FILES="1", SWD_FRESH_INPUT="1")
    wrapper = []
    if os.name != "nt" and not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        wrapper = ["xvfb-run", "-a", "-s", "-screen 0 1280x1024x24"]
    failed = 0
    for case in cases:
        script = check_startup.CASES[case][1]
        last = int(script.rsplit(",", 1)[1].split(":")[0])
        if last >= 4000:
            raise SystemExit(f"{case}: its script runs past frame 4000, where the drive starts")
        env["KR_MAPLE_SCRIPT"] = f"{script},{TOUR}"
        start = time.time()
        result = subprocess.run([*wrapper, str(args.play), str(args.boot), "--disc", str(args.tracks), "--scale",
                                 str(args.scale), "--unthrottled", "--mute", "--frames", str(args.frames),
                                 "--dump-textures", str(args.folder)], env=env, capture_output=True, text=True,
                                timeout=3600)
        log = result.stdout + result.stderr
        written = re.search(r"(\d+) textures written to .*", log)
        print(f"{case}: status {result.returncode} in {time.time() - start:.0f} s; "
              f"{written.group(0) if written else 'no count'}", flush=True)
        if result.returncode:
            failed += 1
            print(log[-2000:], file=sys.stderr)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
