"""Build a local OpenDemolition player from the owner's US V1.001 image.

Uses the selected source bundle's pinned Katana tools and its own native code.
The native compiler step has no disc or extracted executable as input.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

from collections.abc import Callable
import csv
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import swd_release as releases


ROOT = Path(__file__).resolve().parents[1]
WINDOWS = os.name == "nt"
RECOMPILED = "OpenDemolition-recompiled"
MARKER = ".opendemolition-setup"
BASE = "v0.1.0"  # Version of the source baseline before the first GUI release.
VERSION = ".opendemolition-version"
IDENTITY = "OpenDemolition US V1.001 player 1\n"
OPTIONS = "--bindings controls.txt\n--memory saves\n--states states\n"


class InstallError(RuntimeError):
    """An actionable setup error suitable for displaying in the launcher."""


def player_path(folder: Path) -> Path:
    return Path(folder) / ("OpenDemolition.exe" if WINDOWS else "OpenDemolition")


def recompiled_path(folder: Path) -> Path:
    """The other player: the game's own program, which it translates from the disc as it starts, instead of the port"""
    return Path(folder) / (RECOMPILED + (".exe" if WINDOWS else ""))


def source_version(source: Path) -> str:
    path = source / "VERSION.txt"
    tag = path.read_text(encoding="ascii").strip() if path.is_file() else BASE
    releases.version(tag)
    return tag


def _owned(folder: Path) -> bool:
    mark = folder / MARKER
    return mark.is_file() and not mark.is_symlink() and mark.read_bytes() == IDENTITY.encode()


def _built(folder: Path, exe: Path | None = None) -> bool:
    exe = exe or player_path(folder)
    return (exe.is_file() and exe.stat().st_size > 0 and os.access(exe, os.X_OK)
            and (not WINDOWS or (folder / "SDL3.dll").is_file()))


def is_installed(folder: Path) -> bool:
    """True if setup finished and the saved disc path is still usable."""
    folder = Path(folder)
    try:
        if not _owned(folder) or not _built(folder):
            return False
        for name in ("controls.txt", "options.txt", "disc.txt"):
            if not (folder / name).is_file():
                return False
        image = Path((folder / "disc.txt").read_text(encoding="utf-8").rstrip("\r\n"))
        return image.is_absolute() and image.is_file()
    except (OSError, ValueError):
        return False


def _destination(folder: Path, source: Path | None = None) -> Path:
    # Check the supplied path as well as its destination through symlinks.
    target = folder.resolve()
    for path in (Path(os.path.abspath(folder)), target):
        for parent in (path, *path.parents):
            if parent in (ROOT, source) or parent.name.casefold() == ".git" or os.path.lexists(parent / ".git"):
                raise InstallError("Choose a player folder outside the source trees and all Git checkouts.")
    if target.exists() and not target.is_dir():
        raise InstallError("Choose a folder for the player, not a file.")
    target.mkdir(parents=True, exist_ok=True)
    if not _owned(target):
        if any(target.iterdir()):
            raise InstallError("Choose an empty folder or an existing OpenDemolition setup folder.")
        with (target / MARKER).open("xb") as out:
            out.write(IDENTITY.encode())
    for name in (VERSION, "setup.log", "disc.txt", "options.txt", "controls.txt", "SDL3.dll",
                 "saves", "states", player_path(target).name, recompiled_path(target).name):
        child = target / name
        if child.is_symlink() or child.resolve() != child:
            raise InstallError(f"Use a setup folder without redirected entries such as {name}.")
        if child.exists() and not (child.is_dir() if name in ("saves", "states") else child.is_file()):
            raise InstallError(f"Check the conflicting item {child}.")
    return target


def _toolchain(sdl: Path | None, cc: str | None) -> tuple[Path, Path | None]:
    """Match the unpacked SDL layouts accepted by the pinned tools/play.py."""
    mingw = False
    if sdl:
        sdl = Path(sdl).resolve()
        mingw = (sdl / "x86_64-w64-mingw32/include/SDL3/SDL.h").is_file()
        if not mingw and not (sdl / "include/SDL3/SDL.h").is_file():
            raise InstallError("Select the unpacked SDL3 development package containing the SDL3 headers.")
        if WINDOWS:
            dll = sdl / ("x86_64-w64-mingw32/bin/SDL3.dll" if mingw else "lib/x64/SDL3.dll")
            if not dll.is_file() or (not mingw and not (dll.parent / "SDL3.lib").is_file()):
                raise InstallError("Select the x64 SDL3 MinGW package for GCC or the VC package for Clang.")
    elif not shutil.which("pkg-config"):
        raise InstallError("Select the SDL3 development folder or install pkg-config and SDL3 development files.")

    requested = cc or os.environ.get("CC")
    default = ("gcc" if mingw else "clang") if WINDOWS else "cc"
    compiler = shutil.which(requested or default)
    if not compiler and WINDOWS and not requested and not mingw:
        compiler = shutil.which(str(Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "LLVM/bin/clang.exe"))
    if not compiler:
        raise InstallError(f"Could not find {requested or default}. Select the full path to GCC or Clang.")
    if WINDOWS and sdl:
        name = Path(compiler).stem.lower()
        if (mingw and name.startswith("clang")) or (not mingw and "gcc" in name):
            raise InstallError("Match x64 GCC to the SDL3 MinGW package or clang.exe to the VC package.")
    return Path(compiler).absolute(), sdl


def _run(args, work, log, timeout, problem):
    env = dict(os.environ, TMPDIR=str(work), TEMP=str(work), TMP=str(work), PYTHONIOENCODING="utf-8")
    # CREATE_NO_WINDOW applies to console programs. Use the matching console
    # interpreter so the compilers inherit its hidden console under pythonw.
    python = Path(sys.executable)
    if WINDOWS and python.name.lower() == "pythonw.exe":
        console = python.with_name("python.exe")
        if console.is_file():
            python = console
    log.flush()
    try:
        result = subprocess.run([python, "-B", *args], cwd=work, env=env,
                                stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0), timeout=timeout)
    except subprocess.TimeoutExpired as exc:
        raise InstallError(f"Setup timed out. {problem} See {log.name}.") from exc
    if result.returncode:
        raise InstallError(f"{problem} See {log.name}.")


def standalone(source: Path) -> bool:
    """Older releases may still be installed by a newer updater. Do not let
    an incomplete native bundle quietly fall back to the older build path."""
    files = [source / name for name in ("native/program-us-v1.001.csv", "native/swd_program.c",
                                        "katana-recomp/tools/standalone.py", "tools/swd_build.py")]
    if not any(p.is_file() for p in files):
        return False
    for p in files:
        if not p.is_file():
            raise InstallError(f"Missing {p.relative_to(source)}. Restore the complete native source bundle.")
    return True


def _listed(source):
    """Arguments for what native/player.csv lists: tables of the game's functions, and our own code that stands in for them."""
    args = []
    try:
        with (source / "native/player.csv").open(encoding="ascii", newline="") as listing:
            rows = [(row["table"], row["code"]) for row in csv.DictReader(listing)]
    except (OSError, KeyError, UnicodeDecodeError) as exc:
        raise InstallError("Cannot read native/player.csv. Restore the complete OpenDemolition source bundle.") from exc
    for names in rows:
        for flag, name in zip(("--overrides", "--native"), names):
            path = source / "native" / (name or "")
            if path.parent != source / "native" or not path.is_file():
                raise InstallError(f"Missing native/{name}. Restore the complete OpenDemolition source bundle.")
            args.extend([flag, path])
    if not args:
        raise InstallError("native/player.csv is empty. Restore the complete OpenDemolition source bundle.")
    return args


def _native(source):
    """Arguments for our own code in the player.

    The list belongs to the source being built. A launcher that updates to a newer release
    builds that release's list, whatever its own release had.
    """
    args = _listed(source)
    # The port: routines of the game that are in C (docs/port.md). It cannot be in the list, because the
    # installers up to v0.4.0's read that too when they update, and take only files that are directly in
    # native/. For them swd_bundle_play.py adds the port. A source from before v0.5.0 has none.
    table, code = source / "native/port-us-v1.001.csv", sorted((source / "port").glob("*.c"))
    if table.is_file() != bool(code):
        raise InstallError("Missing native/port-us-v1.001.csv or the files of port/. "
                           "Restore the complete OpenDemolition source bundle.")
    native_build = standalone(source)
    if native_build and not code:
        raise InstallError("Missing the game's C sources in port/. Restore the complete native source bundle.")
    if code:
        args.extend(["--overrides", table])
        for path in code:
            args.extend(["--native", path])
        if native_build:
            return ["--standalone", *args, "--overrides", source / "native/program-us-v1.001.csv",
                    "--native", source / "native/swd_program.c"]
        # Older releases need the translated code's wait sites.
        waits = source / "native/waits-us-v1.001.txt"
        if (source / "port/console_picture.c").is_file() and not waits.is_file():
            raise InstallError("Missing native/waits-us-v1.001.txt. Restore the complete OpenDemolition source bundle.")
        if waits.is_file():
            args.extend(["--waits", waits, "--define", "KR_FRAME_CLOCK", "--define", "KR_PATIENCE=KR_CPU_HZ"])
    return args


def recompiled(source):
    """Arguments for a player without the port. There is nothing of the game in it, and so it needs no disc to be built."""
    glue = source / "native/swd_recompiled.c"
    if not glue.is_file() or not (source / "katana-recomp/tools/translate.py").is_file():
        raise InstallError("Missing native/swd_recompiled.c or Katana's translator. Restore the complete source bundle.")
    boot = json.loads((source / "data/known-files.json").read_text(encoding="utf-8"))["builds"][0]["boot_file"]
    return ["--translate", "--boot-sha256", boot["sha256"], "--boot-bytes", str(boot["size"]), *_listed(source), "--native", glue]


def _build(source, boot, work, log, sdl, cc, native=None):
    native = native or _native(source)
    compiler, sdk = _toolchain(sdl, cc)
    alone = "--standalone" in native or "--translate" in native     # without anything from the disc
    program = ["-j", "1"] if alone else [boot]
    args = [source / "katana-recomp/tools/play.py", *program, "--scratch", work, "--cc", compiler,
            *native, "--name", "OpenDemolition",
            "--disc-name", "Star Wars: Demolition (Dreamcast US V1.001)",
            "--allow-warnings"]      # a warning from a compiler we have not tried is no reason to stop
    if sdk:
        args.extend(["--sdl", sdk])
    if WINDOWS and (alone or "gcc" in compiler.stem.lower()):
        args.append("--gui")
    _run(args, work, log, 1800, "Build failed. Check the compiler, SDL3 development files and free space.")
    # new_build() makes one fresh directory under --scratch. Never run or
    # copy a path parsed from diagnostic output.
    name = "kr_play.exe" if WINDOWS else "kr_play"
    players = list(work.glob("kr-headless-*/" + name))
    if len(players) != 1 or not players[0].is_file() or not players[0].stat().st_size:
        raise InstallError(f"The build did not produce a player. See {log.name}.")
    player = players[0]
    if WINDOWS:
        dll = player.with_name("SDL3.dll")
        if not dll.is_file() and not sdk:
            found = shutil.which("SDL3.dll", mode=os.F_OK)
            if found:
                shutil.copy2(found, dll)
        if not dll.is_file():
            raise InstallError("SDL3.dll is missing. Select the full unpacked x64 SDL3 development package.")
    return player


def install(image: Path, folder: Path, sdl: Path | None = None, cc: str | None = None,
            progress: Callable[[str], None] = lambda message: None, *, source: Path | None = None, both: bool = False) -> Path:
    """Verify the image and return an absolute player path. Call from a worker thread.

    With `both`, the recompiled player is built as well, if it is not there yet.
    An updater may provide a verified source tree and a fresh staging folder.
    Existing players are reused, even when a different source is selected.
    """
    try:
        image = Path(image).resolve()
        if image.suffix.lower() not in (".chd", ".gdi") or not image.is_file():
            raise InstallError("Choose your US V1.001 .chd or .gdi image and keep all GDI tracks together.")
        source = ROOT if source is None else Path(source).resolve()
        tools = source / "katana-recomp/tools"
        if not all((tools / tool).is_file() for tool in ("dcdisc.py", "play.py")):
            raise InstallError("The Katana toolkit is missing. Use the complete source bundle or initialize the submodule.")
        known = json.loads((source / "data/known-files.json").read_text(encoding="utf-8"))
        expected = known["builds"][0]["boot_file"]["sha256"]
        folder = _destination(Path(folder), source)
        player = player_path(folder)
        with tempfile.TemporaryDirectory(prefix="swd-", dir=folder) as temp:
            work = Path(temp)
            # Open the log by replacing its directory entry, never truncating
            # a file that might also be linked from elsewhere.
            (work / "setup.log").touch()
            (work / "setup.log").replace(folder / "setup.log")
            with (folder / "setup.log").open("ab") as log:
                boot = None
                if standalone(source):
                    progress("Checking the US V1.001 disc image")
                    _run([tools / "dcdisc.py", "identify", image, "--known", source / "data/known-files.json"],
                         work, log, 180, "Cannot verify the US V1.001 disc. Check the image, GDI tracks or libFLAC.")
                else:
                    progress("Reading your Dreamcast disc image")
                    _run([tools / "dcdisc.py", "extract", image, work / "boot", "/1ST_READ.BIN"],
                         work, log, 180, "Cannot read the disc. Check the image, GDI tracks or libFLAC for cdfl CHDs.")
                    progress("Checking the US V1.001 boot file")
                    boot = work / "boot/1ST_READ.BIN"
                    if not boot.is_file() or hashlib.sha256(boot.read_bytes()).hexdigest() != expected:
                        raise InstallError("This image does not match Star Wars: Demolition, Dreamcast US V1.001.")
                built = other = None
                if not _built(folder):
                    (work / VERSION).write_text(source_version(source) + "\n", encoding="ascii")
                    progress("Building OpenDemolition from C sources." if boot is None else
                             "Compiling OpenDemolition locally. This may take several minutes.")
                    built = _build(source, boot, work, log, sdl, cc)
                if both and not _built(folder, recompiled_path(folder)):
                    progress("Building the recompiled version.")
                    (work / RECOMPILED).mkdir()
                    other = _build(source, None, work / RECOMPILED, log, sdl, cc, recompiled(source))

            progress("Preparing controls and local saves")
            for name in ("saves", "states"):
                (folder / name).mkdir(exist_ok=True)
            if not (folder / "controls.txt").exists():
                shutil.copyfile(source / "play/controls.txt", work / "controls.txt")
                (work / "controls.txt").replace(folder / "controls.txt")
            if not (folder / "options.txt").exists():
                (work / "options.txt").write_text(OPTIONS, encoding="utf-8")
                (work / "options.txt").replace(folder / "options.txt")
            (work / "disc.txt").write_text(str(image) + "\n", encoding="utf-8")
            (work / "disc.txt").replace(folder / "disc.txt")
            if other:
                if WINDOWS and not built:
                    other.with_name("SDL3.dll").replace(folder / "SDL3.dll")
                other.replace(recompiled_path(folder))
            if built:
                (work / VERSION).replace(folder / VERSION)
                if WINDOWS:
                    built.with_name("SDL3.dll").replace(folder / "SDL3.dll")
                built.replace(player)
        progress("OpenDemolition is ready")
        return player
    except (KeyError, IndexError, TypeError, json.JSONDecodeError) as exc:
        raise InstallError("Cannot read data/known-files.json. Restore the complete OpenDemolition source bundle.") from exc
    except (OSError, ValueError) as exc:
        raise InstallError(f"Setup could not access a required file. Check the paths and write permissions. {exc}") from exc
