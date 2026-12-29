#!/usr/bin/env python3
"""Check the standalone C runner directly against the US V1.001 frame-clock recordings.

The comparison uses only the local disc and the compiled C runner. See docs/native.md
for the two builds used to establish the digests and for limitations of the audio check.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

if __package__:
    from .check_startup import CASES
else:
    from check_startup import CASES

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = ROOT / "data/native-us-v1.001.json"
SMOKE = ("logos", "shell", "steer")
# Two dumps of the disc are about, with the same program. In the second, which is the one in
# data/known-files.json, the music tracks begin 672 samples (15 ms) later. What has music in it is recorded for both.
DUMPS = ("the music of the first dump", "the music of the dump in data/known-files.json")


def scratch_folder(directory):
    resolved = directory.resolve()
    for path in (Path(os.path.abspath(directory)), resolved):
        if any(p == ROOT or p.name.casefold() == ".git" or os.path.lexists(p / ".git")
               for p in (path, *path.parents)):
            raise ValueError("choose --scratch outside source trees and Git checkouts")
    resolved.mkdir(parents=True, exist_ok=True)
    return resolved


def signatures(folder, log, audio):
    if b"native C, verified 3813220 bytes of game data at 8c010000" not in log:
        raise ValueError("expected the standalone US V1.001 runner")
    if b"cycle target at virtual cycle " not in log or b"ignoring KR_" in log:
        raise ValueError("did not finish the requested script")
    if audio != "off" and (b"audio frames=" not in log or b"error=write" in log):
        raise ValueError("did not finish the audio file")
    pictures = (folder / "pictures.txt").read_bytes().replace(b"\r\n", b"\n")
    result = {"pictures": hashlib.sha256(pictures).hexdigest()}
    if audio != "off":
        digest = hashlib.sha256()
        with (folder / "mix.wav").open("rb") as f:
            for block in iter(lambda: f.read(1024 * 1024), b""):
                digest.update(block)
        result[audio] = digest.hexdigest()
    return result


def run_case(runner, disc, scratch, case, audio, timeout):
    cycles, script = CASES[case]
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("KR_", "SWD_", "PORT_CHECK_"))}
    with tempfile.TemporaryDirectory(dir=scratch, prefix="native-check-") as name:
        env.update(KR_DISC=str(disc), KR_CYCLES=str(cycles), KR_TIMEOUT=str(timeout),
                   KR_PICTURES="pictures.txt", KR_PICTURES_TEXTURES="400000-800000",
                   TEMP=name, TMP=name, TMPDIR=name, XDG_CACHE_HOME=name)
        if script:
            env["KR_MAPLE_SCRIPT"] = script
        if audio != "off":
            env["KR_AUDIO"] = "mix.wav"
        if audio == "hd":
            env.update(KR_AUDIO_HD="1", KR_AUDIO_RAMP="88")
        proc = subprocess.run([runner], env=env, cwd=name, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, timeout=timeout + 15)
        if proc.returncode:
            raise ValueError(f"runner exited {proc.returncode}\n{proc.stdout[:500].decode('utf-8', 'replace')}")
        return signatures(Path(name), proc.stdout, audio)


def differences(expected, actual, dump=None):
    """what differs from a case's recordings, and which dump they say this is: all cases have to say the same"""
    different = []
    for key, value in actual.items():
        known = expected[key]
        if isinstance(known, str):
            if value != known:
                different.append(key)
        elif value not in known or dump not in (None, known.index(value)):
            different.append(key)
        else:
            dump = known.index(value)
    return different, dump


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runner", type=Path, help="trusted local runner from swd_build.py --headless")
    parser.add_argument("disc", type=Path, help="US V1.001 disc image with all audio tracks")
    parser.add_argument("--scratch", type=Path, required=True, help="temporary output directory outside Git")
    parser.add_argument("--audio", choices=("standard", "hd", "off"), default="standard",
                        help="check the standard mix, HD mix with 2 ms ramps, or only pictures")
    parser.add_argument("--timeout", type=int, default=180, help="seconds per case")
    choice = parser.add_mutually_exclusive_group()
    choice.add_argument("--suite", choices=("smoke", "all"), default="smoke",
                        help="logos, shell and steering (default), or all 21 input scripts")
    choice.add_argument("--case", choices=CASES)
    args = parser.parse_args(argv)
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    cases = (args.case,) if args.case else CASES if args.suite == "all" else SMOKE
    try:
        expected = json.loads(REFERENCE.read_text(encoding="utf-8"))
        runner, disc = args.runner.resolve(strict=True), args.disc.resolve(strict=True)
        scratch = scratch_folder(args.scratch)
        failed, dump = 0, None
        for case in cases:
            actual = run_case(runner, disc, scratch, case, args.audio, args.timeout)
            different, dump = differences(expected[case], actual, dump)
            if different:
                failed += 1
                for key in different:
                    known = expected[case][key]
                    print(f"{case} {key} differs, expected {known if isinstance(known, str) else ' or '.join(known)}, "
                          f"got {actual[key]}", file=sys.stderr)
            else:
                print(case, "matched", " and ".join(actual), flush=True)
        print(f"{len(cases) - failed}/{len(cases)} native cases matched" + (f", with {DUMPS[dump]}" if dump is not None else ""))
        return int(failed != 0)
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as exc:
        print(f"Native check failed: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
