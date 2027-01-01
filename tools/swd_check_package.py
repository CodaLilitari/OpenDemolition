"""Look at a download that swd_package.py has made: that it has what it should and nothing else, and that it starts.

    python3 -B tools/swd_check_package.py ../dc-work/downloads/OpenDemolition-v0.5.1-linux-x64.tar.gz

unpacks it into a new folder, and starts its programs if they are for the system that this runs on. That needs no disc: a
file that is none has to be refused. With --disc, the game itself plays for a few seconds as well. --local is for one that
was made here and only has to run here.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile

import swd_package
import swd_release

ROOT = Path(__file__).resolve().parents[1]
NAMES = ("windows-x64.zip", "linux-x64.tar.gz", "macos-universal.tar.gz")
SDL3 = {"windows": "SDL3.dll", "linux": "libSDL3.so.0", "macos": "libSDL3.0.dylib"}
OLDEST_GLIBC = (2, 35)                              # Ubuntu 22.04
# What a program may need of the system. A name can go on after these: api-ms-win-crt-runtime-l1-1-0.dll
SYSTEMS_OWN = {
    "windows": ("kernel32.dll", "msvcrt.dll", "ucrtbase.dll", "api-ms-win-crt-", "user32.dll", "ws2_32.dll", "advapi32.dll", "sdl3.dll"),
    "linux": ("libc.so.6", "libm.so.6", "ld-linux-x86-64.so.2", "libsdl3.so.0"),
    "macos": ("/usr/lib/libsystem.b.dylib", "@rpath/libsdl3.0.dylib"),
}


# What the start window keeps, and what the game gets for it. What it does not know, or cannot be, does not count.
SETTINGS = (
    ("", "--scale|2"),
    ("# a note\nscale = 3\nwidescreen = 1\nfullscreen = 1\nmsaa = 4\nhd-picture = 1\nhd-cinematics = 1080\nhd-audio = 1\nramp = 1\npreload-chd = 1\n",
     "--scale|3|--aspect|window|--fullscreen|--msaa|4|--hd-picture|--hd-cinematics|--hd-audio|--ramp|2|--preload-chd"),
    ("recompiled = 1\nwidescreen = 1\nfullscreen = 1\n", "--scale|2|--fullscreen"),
    ("scale = 9\nmsaa = 3\nfullscreen = yes\nhd-cinematics = 2160\nnews = 1\nscale\n", "--scale|2|--4k-cinematics"),
    ("scale = 8\nsurface-filter = 8\nlinear-light = 1\nsharpen = 40\n",
     "--scale|8|--surface-filter|8|--hd-picture|--linear-light|--sharpen|40"),
    ("surface-filter = 3\nsharpen = 200\nlinear-light = 2\n", "--scale|2"),
    ("recompiled = 1\nsurface-filter = 16\nlinear-light = 1\nsharpen = 20\n", "--scale|2|--hd-picture"),
    ("textures = 1\ntexture-pack = {folder}\n", "--scale|2|--textures|{folder}"),
    ("textures = 2\ntexture-pack = {folder}\n", "--scale|2|--textures|{folder}|--preload-textures"),
    ("textures = 1\ntexture-pack = {folder}/gone\n", "--scale|2"),
)


def require(is_so, message):
    if not is_so:
        raise ValueError(message)


def contents(system):
    """{name in the folder: whether it is a program}"""
    exe = ".exe" if system == "windows" else ""
    programs = [swd_package.NAME + end + exe for end in ("", "-Setup", *swd_package.PLAYERS)]
    texts = ["QUICKSTART.txt", "VERSION.txt", *(f"licenses/{name}" for name in
             (*swd_package.NOTICES.values(), *swd_package.AT_THE_END.values(), "SDL3.txt"))]
    return {**dict.fromkeys(programs, True), SDL3[system]: system == "macos", **dict.fromkeys(texts, False)}


def unpack(archive, folder):
    """the files as {name: whether it can be started}, unpacked into a new folder; nothing can go anywhere else"""
    found = {}

    def name_of(path, plain):
        parts = path.split("/")
        require(plain and parts[0] == swd_package.FOLDER and len(parts) > 1 and all(map(swd_release._component, parts)), f"{path} does not belong there")
        name = "/".join(parts[1:])
        require(name not in found, f"{path} is there twice")
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        return name

    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as packed:
            for entry in packed.infolist():
                name = name_of(entry.orig_filename, not entry.is_dir())
                (folder / name).write_bytes(packed.read(entry))
                found[name] = bool(entry.external_attr >> 16 & 0o111)
    else:
        with tarfile.open(archive, "r:gz") as packed:
            for entry in packed:
                name = name_of(entry.name, entry.isfile())
                (folder / name).write_bytes(packed.extractfile(entry).read())
                (folder / name).chmod(entry.mode & 0o755)
                found[name] = bool(entry.mode & 0o111)
    return found


def said(*command):
    return subprocess.run(command, capture_output=True, text=True, errors="replace", check=True, timeout=60).stdout


def needs(program, system):
    """the libraries that a program asks for"""
    if system == "macos":                           # The lines between are for the kinds of Macs.
        return [line.split(" (")[0].strip() for line in said("otool", "-L", program).splitlines() if line.startswith("\t")]
    pattern = r"DLL Name: (\S+)" if system == "windows" else r"NEEDED\s+(\S+)"
    return re.findall(pattern, said("objdump", "-p", program))


def look(folder, system, local=False):
    """what one sees without starting anything"""
    tools = shutil.which("otool" if system == "macos" else "objdump")
    for name, starts in contents(system).items():
        path = folder / name
        require(path.stat().st_size, f"{name} is empty")
        if not starts or name == SDL3[system] or not tools:
            continue
        for library in needs(path, system):
            require(library.lower().startswith(SYSTEMS_OWN[system]), f"{name} needs {library}, which not everybody has")
        if system == "linux" and not local:
            newest = max(tuple(map(int, v.split("."))) for v in re.findall(r"GLIBC_([\d.]+)", said("objdump", "-T", path)))
            require(newest <= OLDEST_GLIBC, f"{name} needs glibc {'.'.join(map(str, newest))}")
        if system == "macos" and not local:
            macs = said("lipo", "-archs", path).split()
            require(sorted(macs) == sorted(swd_package.MACS), f"{name} is for {macs}")
            for mac in macs:
                oldest = re.search(r"minos ([\d.]+)", said("otool", "-arch", mac, "-l", path))
                require(oldest and oldest[1] == swd_package.OLDEST_MACOS, f"{name} is for macOS {oldest and oldest[1]} on ({mac})")
    # A routine that Katana translated would be called f_8C010000 or so. None of them can be in here. The recompiled player makes
    # them on the player's own computer, and gives them no names.
    for name in swd_package.PLAYERS:
        name = swd_package.NAME + name + ".exe" * (system == "windows")
        game = (folder / name).read_bytes()
        require(not re.search(rb"[\0_]f_8c0[0-9a-f]{5}\0", game), f"there is translated code in {name}")
        for path in (ROOT, Path.home()):
            require(os.fsencode(path) + b"/" not in game, f"{name} names a folder of this computer, {path}")


def run(folder, command, wanted=0, **more):
    result = subprocess.run([folder / command[0], *command[1:]], cwd=folder, capture_output=True, timeout=120, **more)
    require(result.returncode == wanted, f"{' '.join(map(str, command))} ended with {result.returncode}, not {wanted}: "
                                         f"{result.stderr.decode(errors='replace')[-600:]}")
    return result.stdout.decode("utf-8", "replace")


def bring_over(folder, window, system):
    """the saves of a player that Setup.pyw built, from where that keeps them on this system"""
    home = folder.parent / "home"
    data = home / {"windows": "", "linux": "", "macos": "Library/Application Support"}[system] / "OpenDemolition"
    env = dict(os.environ, HOME=str(home), LOCALAPPDATA=str(home), XDG_DATA_HOME=str(home))
    before = sorted(folder.iterdir())
    run(folder, [window, "--bring-over"], 1, env=env)                       # there is none
    require(sorted(folder.iterdir()) == before, "something was written although there was nothing to bring over")
    for place in (data / "player", home / "Jeux é \u6620 \U0001F3AE"):       # the usual one, and one that somebody chose
        (place / "saves").mkdir(parents=True)
        (place / "saves/A1.bin").write_bytes(place.name.encode())
        (place / "controls.txt").write_text("# mine\n", encoding="utf-8")
        said = run(folder, [window, "--bring-over"], env=env)
        require(place.name in said and (folder / "saves/A1.bin").read_bytes() == place.name.encode()
                and (folder / "controls.txt").read_text(encoding="utf-8") == "# mine\n", f"the saves in {place} were not brought over")
        require((place / "saves/A1.bin").is_file(), "the earlier version lost its saves")
        run(folder, [window, "--bring-over"], 1, env=env)                   # What is here now stays.
        for name in ("saves", "states"):
            shutil.rmtree(folder / name)
        for name in ("controls.txt", "options.txt"):
            (folder / name).unlink()
        (data / "launcher.json").write_text(json.dumps({"folder": str(home / "Jeux é \u6620 \U0001F3AE"), "scale": 2}) + "\n", encoding="utf-8")


def together(folder, command, system):
    """what else may happen while the start window writes: more of them, and a program that looks into a file and keeps it"""
    begin = lambda: subprocess.Popen([folder / command[0], *command[1:]], cwd=folder, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    ends = lambda process: (process.communicate(timeout=120)[1].decode(errors="replace"), process.returncode)
    for says, code in map(ends, [begin() for _ in range(8)]):
        require(code == 0, f"of eight at the same moment, one ended with {code}: {says}")
    if system == "windows":                         # What Python has open, nobody can replace there.
        with (folder / "disc.txt").open("rb"):
            process, until = begin(), time.time() + 60
            while time.time() < until and not list(folder.glob("disc.txt.*")):
                time.sleep(0.001)
            time.sleep(0.4)
        says, code = ends(process)
        require(code == 0, f"while another program looked into disc.txt it ended with {code}: {says}")
    require(all((folder / name).stat().st_size for name in ("controls.txt", "options.txt", "settings.txt", "disc.txt"))
            and not list(folder.glob("*.new")), "its files are not whole, or there is one too many")


def start_the_chosen_one(folder, window):
    """the game by its start window, which goes away: the port, and the one that translates the program on the disc"""
    log = folder / "last-run.log"
    for recompiled in (0, 1):
        (folder / "settings.txt").write_text(f"recompiled = {recompiled}\n", encoding="utf-8")
        log.unlink(missing_ok=True)
        run(folder, [window, "--frames", "120", "--mute", "--unthrottled", "--scale", "1"], env=dict(os.environ, KR_PLAY_NO_BOXES="1"))
        until, said = time.time() + 60, ""
        while "render requests" not in said and time.time() < until:
            time.sleep(0.2)
            said = log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""
        require("render requests" in said, f"the start window did not start the game:\n{said[-1500:]}")
        require(("functions translated" in said) == bool(recompiled), "the start window started the other game")


def start(folder, system, tag, disc=None):
    """its programs, without a disc; then with one"""
    exe = ".exe" if system == "windows" else ""
    window, setup, *games = (swd_package.NAME + end + exe for end in ("", "-Setup", *swd_package.PLAYERS))
    before = sorted(path.name for path in folder.iterdir())
    require(run(folder, [window, "--version"]).strip() == tag, "the start window has another version")
    fake = folder.parent / "no disc.chd"
    fake.write_bytes(b"This is not a disc.\n" * 400)
    require("not a disc" in run(folder, [window, "--check-disc", fake], 2), "a file that is no disc was not refused")
    run(folder, [window, "--configure", fake], 2)
    picture = folder.parent / "window.png"
    for page in ([], ["enhancements"], ["controls"], ["saves"]):
        run(folder, [window, "--picture", picture, *page])
        data = picture.read_bytes()
        require(data[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", data[16:24]) == (864, 658), "the window was not drawn")
    # Use a real file before the disc-dependent checks. The default bindings alone
    # cannot tell us whether the player opens the UTF-8 paths the launcher gives it.
    controls = folder.parent / "controls \u6620 \U0001F3AE.txt"
    controls.write_text("a = key:LShift\n", encoding="ascii")
    for game in games:
        require("start" in run(folder, [game, "--print-bindings"]), f"{game} does not say its controls")
        said = run(folder, [game, "--bindings", controls, "--print-bindings"], env=dict(os.environ, KR_PLAY_NO_BOXES="1"))
        require("a = key:LShift" in said, f"{game} did not read {controls}")
    for settings, arguments in SETTINGS:
        (folder / "settings.txt").write_text(settings.format(folder=folder), encoding="utf-8")
        wanted = arguments.format(folder=folder).split("|")
        require(run(folder, [window, "--arguments"]).splitlines() == wanted, f"these settings are not {wanted}:\n{settings}")
    # One launch keeps the display, texture, audio and disc choices, then leaves the manual settings intact.
    manual = ("scale = 3\nfullscreen = 1\nwidescreen = 1\ntextures = 2\ntexture-pack = " + str(folder) +
              "\nmsaa = 2\nsharpen = 40\nhd-audio = 1\nramp = 1\npreload-chd = 1\n")
    (folder / "settings.txt").write_text(manual, encoding="utf-8")
    graphics = ["--msaa", "4", "--surface-filter", "16", "--hd-picture", "--linear-light", "--sharpen", "20", "--4k-cinematics"]
    shared = ["--aspect", "window", "--fullscreen", "--textures", str(folder), "--preload-textures"]
    sound = ["--hd-audio", "--ramp", "2", "--preload-chd"]
    require(run(folder, [window, "--arguments", "--quality-4k"]).splitlines() ==
            ["--scale", "8", *shared, *graphics, *sound], "the native 4K preset changed other preferences")
    require(run(folder, [window, "--arguments"]).splitlines() ==
            ["--scale", "3", *shared, "--msaa", "2", "--hd-picture", "--sharpen", "40", *sound],
            "the 4K preset was saved over the manual settings")
    (folder / "settings.txt").unlink()
    bring_over(folder, window, system)
    require(sorted(path.name for path in folder.iterdir()) == before, "something was written without being asked")
    # The window itself, on a screen that is none. It stays until it is told to go.
    env = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_RENDER_DRIVER="software")
    process = subprocess.Popen([folder / setup], cwd=folder, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(3)
    still = process.poll()
    process.kill()
    process.wait(timeout=30)
    require(still is None, f"the start window went away by itself ({still})")
    if disc:
        together(folder, [window, "--configure", disc], system)
        for game in games:
            run(folder, [game, "--frames", "240", "--mute", "--unthrottled", "--scale", "1"], env=dict(os.environ, KR_PLAY_NO_BOXES="1"))
            log = (folder / "last-run.log").read_text(encoding="utf-8", errors="replace")
            require("0 dropped, 0 unsupported" in log and (folder / "saves/A1.bin").is_file(), f"{game} did not play:\n{log[-1500:]}")
        start_the_chosen_one(folder, window)


def check(archive, runs=True, disc=None, local=False):
    tag = (ROOT / "VERSION.txt").read_text(encoding="ascii").strip()
    ends = [name for name in NAMES if archive.name == f"{swd_package.NAME}-{tag}-{name}"]
    require(len(ends) == 1, f"{archive.name} is no name for a download of {tag}")
    system = ends[0].split("-")[0]
    with tempfile.TemporaryDirectory(prefix="Spiele é ") as temp:           # not every folder has a simple name
        folder = Path(temp).resolve() / swd_package.FOLDER
        folder.mkdir()
        found, wanted = unpack(archive, folder), contents(system)
        require(found.keys() == wanted.keys(), f"different from what should be there: {', '.join(sorted(found.keys() ^ wanted.keys()))}")
        require(found == wanted, f"wrong permissions: {', '.join(name for name in wanted if found[name] != wanted[name])}")
        require((folder / "VERSION.txt").read_text(encoding="ascii").strip() == tag, "VERSION.txt has another version")
        guide = (folder / "QUICKSTART.txt").read_text(encoding="utf-8")
        require(tag in guide and not re.search(r"[{}|]", guide), "QUICKSTART.txt is not finished")
        look(folder, system, local)
        ours = {"nt": "windows"}.get(os.name, "macos" if sys.platform == "darwin" else "linux")
        if runs and system == ours:
            start(folder, system, tag, disc)
    print(f"{archive.name}: {archive.stat().st_size:,} bytes, SHA-256 {hashlib.sha256(archive.read_bytes()).hexdigest()}"
          + ("" if runs and system == ours else ", looked at and not started"))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("archives", nargs="+", type=Path)
    parser.add_argument("--disc", type=Path, help="your disc image, to play for a few seconds; that needs a screen")
    parser.add_argument("--local", action="store_true", help="it was made here for this computer, not for older systems")
    parser.add_argument("--all", action="store_true", help="fail if it is not one for each system")
    args = parser.parse_args(argv)
    try:
        if args.all:
            tag = (ROOT / "VERSION.txt").read_text(encoding="ascii").strip()
            wanted = {f"{swd_package.NAME}-{tag}-{name}" for name in NAMES}
            require({path.name for path in args.archives} == wanted, f"these should be there: {', '.join(sorted(wanted))}")
        for archive in args.archives:
            check(archive, disc=args.disc and args.disc.resolve(strict=True), local=args.local)
        return 0
    except (OSError, ValueError, subprocess.SubprocessError, tarfile.TarError, zipfile.BadZipFile) as exc:
        print(f"OpenDemolition package: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
