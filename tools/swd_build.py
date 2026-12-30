"""Build the native player or headless runner without reading a game disc.
--recompiled builds the other player: the game's own program, which it translates
from the disc as it starts. That needs no disc for the build either.
Only --reference calls the recompiler, for an owner's local comparison.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import swd_install

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "katana-recomp/tools"
DISC = "Star Wars: Demolition (Dreamcast US V1.001)"


def program_args(source, reference=None, recompiled=False):
    if reference is not None:
        game = json.loads((source / "data/known-files.json").read_text(encoding="utf-8"))["builds"][0]["boot_file"]
        if reference.stat().st_size != game["size"] or hashlib.sha256(reference.read_bytes()).hexdigest() != game["sha256"]:
            raise ValueError("the reference needs the original US V1.001 1ST_READ.BIN")
        return [reference]
    if recompiled:
        return swd_install.recompiled(source)
    if not swd_install.standalone(source):
        raise ValueError("this source tree has no standalone port")
    return swd_install._native(source)


def build(args):
    scratch = args.scratch.resolve()
    for parent in (Path(os.path.abspath(args.scratch)), scratch):
        if any(p == ROOT or p.name.casefold() == ".git" or os.path.lexists(p / ".git")
               for p in (parent, *parent.parents)):
            raise ValueError("choose a scratch directory outside a source checkout")
    scratch.mkdir(exist_ok=True, parents=True)
    env = dict(os.environ, TEMP=str(scratch), TMP=str(scratch), TMPDIR=str(scratch),
               XDG_CACHE_HOME=str(scratch), PYTHONDONTWRITEBYTECODE="1")
    tool = TOOLS / ("headless.py" if args.headless else "play.py")
    options = ["--scratch", scratch, "-j", str(args.jobs)]
    if args.cc:
        cc = Path(args.cc)
        options.extend(["--cc", cc.resolve() if cc.is_file() else args.cc])
    if args.headless:
        options.append("--build-only")
    else:
        name = "OpenDemolition Reference" if args.reference else "OpenDemolition"
        options.extend(["--name", name, "--disc-name", DISC])
        if args.sdl:
            options.extend(["--sdl", args.sdl.resolve()])
        if args.gui:
            options.append("--gui")
    if args.discard_intermediates:
        options.append("--discard-intermediates")
    with tempfile.TemporaryDirectory(dir=scratch, prefix="swd-build-") as folder:
        temp = Path(folder)
        reference = args.reference.resolve() if args.reference else None
        if reference and reference.suffix.lower() in (".chd", ".gdi"):
            out = temp / "local"
            subprocess.run([sys.executable, "-B", TOOLS / "dcdisc.py", "extract", reference, out, "/1ST_READ.BIN"],
                           cwd=temp, env=env, timeout=180, check=True)
            reference = out / "1ST_READ.BIN"
        program = program_args(ROOT, reference, args.recompiled)
        if args.headless and args.recompiled:               # The runner translates what it is given.
            del program[program.index("--boot-sha256"):program.index("--boot-bytes") + 2]
        return subprocess.run([sys.executable, "-B", tool, *program, *options], cwd=temp, env=env,
                              timeout=2700).returncode


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scratch", type=Path, required=True, help="external build directory")
    parser.add_argument("--sdl", type=Path, help="unpacked SDL3 development folder for Windows")
    parser.add_argument("--cc", help="GCC or Clang executable")
    parser.add_argument("-j", "--jobs", type=int, choices=range(1, 5), default=1)
    parser.add_argument("--gui", action="store_true", help="no console window on Windows")
    parser.add_argument("--headless", action="store_true", help="build the test runner without SDL3")
    parser.add_argument("--discard-intermediates", action="store_true", help="keep only the built program and SDL if needed")
    parser.add_argument("--recompiled", action="store_true",
                        help="build the player with the game's own program, which it translates from the disc as it starts")
    parser.add_argument("--reference", type=Path, metavar="LOCAL_FILE",
                        help="build the separate recompiled reference using a US V1.001 CHD, GDI or 1ST_READ.BIN")
    args = parser.parse_args(argv)
    if args.headless and (args.gui or args.sdl):
        parser.error("--gui and --sdl apply only to the windowed player")
    if args.recompiled and args.reference:
        parser.error("choose --recompiled or --reference")
    try:
        return build(args)
    except (OSError, ValueError, subprocess.SubprocessError, swd_install.InstallError) as exc:
        print(f"OpenDemolition build: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
