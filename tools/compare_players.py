"""Play the same runs with two headless players, and compare the whole machine after every frame.

    python3 -B tools/swd_build.py --headless --scratch ../dc-work/here
    python3 -B tools/swd_build.py --headless --scratch ../dc-work/arm64 --cc aarch64-linux-gnu-gcc
    python3 -B tools/compare_players.py PATH_TO/kr_headless "qemu-aarch64 -L /usr/aarch64-linux-gnu PATH_TO_THE_OTHER/kr_headless" DISC --work ../dc-work/both

An online match needs the game to go the same way on every computer, so this is for another compiler, and for another
processor, which an emulator can stand in for. The runs are those of tools/swd_port.py, without memory units. What is
compared are the fingerprints that Katana's KR_STATE_HASHES writes: of what the game sees, and of the mixer behind it.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import shlex
import subprocess
import sys
import time

import swd_port

OURS = ("KR_", "PORT_", "SWD_")                     # Nothing of the caller's own may change a run.
NOT_HERE = ("KR_MAPLE_MEMORY", "PORT_")             # for tools/swd_port.py alone


def play(player, case, disc, file, timeout):
    """(exit status, one line for every frame, what it said)"""
    cycles, more = swd_port.GAME.cases()[case]
    env = {name: value for name, value in os.environ.items() if not name.startswith(OURS)}
    env |= {name: value for name, value in more.items() if not name.startswith(NOT_HERE)}
    env |= {"KR_CYCLES": str(cycles), "KR_TIMEOUT": str(timeout), "KR_DISC": str(disc), "KR_STATE_HASHES": str(file)}
    file.unlink(missing_ok=True)
    result = subprocess.run(player, env=env, capture_output=True, text=True, errors="replace", cwd=file.parent)
    return result.returncode, file.read_text(encoding="ascii").splitlines() if file.is_file() else [], result.stderr


def compare(case, players, disc, work, timeout):
    """(frames, what is wrong or None)"""
    began = time.monotonic()
    ends = [play(player, case, disc, work / f"{case}-{name}.txt", timeout) for name, player in zip(("one", "other"), players)]
    (one, first, said), (other, second, also) = ends
    wrong = None
    if one or other or not first:
        wrong = f"ended with {one} and {other}\n{(said if one or not first else also)[-1500:]}"
    elif first != second:
        at = next((i for i, (a, b) in enumerate(zip(first, second)) if a != b), min(len(first), len(second)))
        differ = sum(a != b for a, b in zip(first, second)) + abs(len(first) - len(second))
        wrong = f"{differ:,} of {len(first):,} frames differ, first {at + 1:,}"
    print(f"{case}: {wrong or f'{len(first):,} frames, all the same'} ({time.monotonic() - began:.0f} s)", flush=True)
    return len(first), wrong


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("one", help="a headless player")
    parser.add_argument("other", help="the other one, with what it needs to run here, in one argument")
    parser.add_argument("disc", type=Path)
    parser.add_argument("--work", type=Path, required=True, help="a folder outside this checkout for the fingerprints")
    parser.add_argument("--cases", help="only these, separated by commas")
    parser.add_argument("-j", "--jobs", type=int, default=1, help="runs side by side")
    parser.add_argument("--timeout", type=int, default=7200, help="seconds that one may take")
    args = parser.parse_args(argv)
    known = swd_port.GAME.cases()
    cases = args.cases.split(",") if args.cases else list(known)
    if set(cases) - set(known):
        parser.error(f"there is no {', '.join(sorted(set(cases) - set(known)))}")
    work = args.work.resolve()
    if work.is_relative_to(swd_port.ROOT):
        parser.error("--work has to be outside this checkout")
    work.mkdir(parents=True, exist_ok=True)
    players = []
    for command in (args.one, args.other):
        words = shlex.split(command, posix=os.name != "nt")
        players.append([str(Path(word).resolve()) if Path(word).is_file() else word for word in words])
    disc = args.disc.resolve(strict=True)
    with ThreadPoolExecutor(args.jobs) as pool:
        ends = list(pool.map(lambda case: compare(case, players, disc, work, args.timeout), cases))
    wrong = sum(what is not None for _, what in ends)
    print(f"In all {sum(frames for frames, _ in ends):,} frames. Runs that differ: {wrong} of {len(cases)}")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
