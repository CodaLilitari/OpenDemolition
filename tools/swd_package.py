"""Make the download that needs neither Python nor a compiler: the native player, the recompiled one, their start window and SDL3.

    python3 -B tools/swd_package.py --sdl SDL3_PREFIX --scratch ../dc-work/package --out ../dc-work/downloads

makes it for the system that this runs on, or for Windows with --cc x86_64-w64-mingw32-gcc. SDL3_PREFIX is where SDL3 was
installed to after building it from source, or the unpacked "mingw" development archive of SDL3 for Windows. The one for
macOS has every program twice, for Macs with an Apple chip and with an Intel one, and needs an SDL3 like that
(tools/build_sdl3.sh). There is no disc in this, and nothing that comes from one. tools/swd_check_package.py looks at the
result.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile

import swd_build
import swd_install
import swd_release

ROOT = Path(__file__).resolve().parents[1]
KIT = ROOT / "katana-recomp"
CHD = KIT / "third_party/libchdr"
sys.path.insert(1, str(KIT / "tools"))
from headless import CHD_FLAGS, CHD_OWN_FLAGS  # noqa: E402  (Katana's)
from play import gui_flags  # noqa: E402

NAME = "OpenDemolition"
FOLDER = NAME                                       # in the archive: the same in each version, so that one goes over another
LAUNCHER = ("start.c", "controls.c", "paint.c", "disc.c")
PLAYERS = ("-game", "-recompiled")
OLDEST_MACOS = "11.0"
MACS = ("arm64", "x86_64")
# What stands in the download, besides the programs: where it is here, and there
NOTICES = {
    "LICENSE": "OpenDemolition.txt", "LICENSE-ADDENDUM.md": "OpenDemolition addendum.md", "NOTICE": "OpenDemolition notice.txt",
    "katana-recomp/LICENSE": "katana-recomp.txt", "katana-recomp/LICENSE-ADDENDUM.md": "katana-recomp addendum.md",
    "katana-recomp/NOTICE": "katana-recomp notice.txt",
    "katana-recomp/third_party/libchdr/LICENSE.txt": "libchdr.txt",
    "katana-recomp/third_party/libchdr/deps/lzma-26.02/LICENSE": "LZMA SDK.txt",
    "katana-recomp/third_party/libchdr/deps/miniz-3.1.2/LICENSE": "miniz.txt",
    "katana-recomp/third_party/libchdr/deps/zstd-1.6.0/LICENSE": "Zstandard.txt",
    "launcher/fonts/LICENSE.txt": "Roboto.txt",
}
# These say it at their end: the file, a line that is there only once, and how it is called there
AT_THE_END = {
    "katana-recomp/third_party/libchdr/include/dr_libs/dr_flac.h": "dr_flac.txt",
    "launcher/stb_truetype.h": "stb_truetype.txt",
}
CHOICE = "This software is available "


class System:
    """What is different between the systems"""

    def __init__(self, cc):
        self.windows = os.name == "nt" or "mingw" in Path(cc).name.lower()
        self.mac = sys.platform == "darwin" and not self.windows
        self.exe = ".exe" if self.windows else ""
        self.name = "windows" if self.windows else "macos" if self.mac else "linux"

    def machine(self, cc):
        """as the compiler has it: x64 or arm64; on macOS both"""
        if self.mac:
            return "universal"
        target = subprocess.run([cc, "-dumpmachine"], capture_output=True, text=True, check=True).stdout.split("-")[0].lower()
        for names, ours in ((("x86_64", "amd64"), "x64"), (("aarch64", "arm64"), "arm64")):
            if target in names:
                return ours
        raise ValueError(f"no download is made for {target}")

    def suffix(self, cc):
        return f"{self.name}-{self.machine(cc)}" + (".zip" if self.windows else ".tar.gz")


def sdl(prefix, system):
    """(flags to compile with, flags to link with, the library that goes along)"""
    prefix = prefix.resolve()
    both = [flag for arch in MACS for flag in ("-arch", arch)] if system.mac else []
    if system.windows:
        if (prefix / "x86_64-w64-mingw32").is_dir():
            prefix = prefix / "x86_64-w64-mingw32"
        # Without the time in it, the same compiler makes the same program anywhere.
        library, link = prefix / "bin/SDL3.dll", ["-Wl,--no-insert-timestamp"]
    elif system.mac:
        library, link = prefix / "lib/libSDL3.0.dylib", ["-Wl,-rpath,@executable_path", *both]
    else:
        library, link = prefix / "lib/libSDL3.so.0", ["-Wl,-rpath,$ORIGIN"]
    for path in (prefix / "include/SDL3/SDL.h", library):
        if not path.is_file():
            raise ValueError(f"there is no {path}")
    # Where this checkout is on this computer is nobody's business, but C's assert() would name it.
    return ["-I", str(prefix / "include"), f"-ffile-prefix-map={ROOT}=.", *both], ["-L", str(prefix / "lib"), "-lSDL3", *link], library


def assets(work, tag):
    """launcher/assets.h: a C file with the version, the letters, the picture, the usual controls and what the disc is known by"""
    boot = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"][0]["boot_file"]

    def numbers(data):
        return ",".join(map(str, data))

    controls = (ROOT / "play/controls.txt").read_bytes().replace(b"\r\n", b"\n")
    lines = ["/* written by tools/swd_package.py */", '#include "assets.h"', f'const char swd_version[] = "{tag}";']
    for name, path in (("swd_font_regular", "launcher/fonts/Roboto-Regular.ttf"), ("swd_font_bold", "launcher/fonts/Roboto-Bold.ttf"),
                       ("swd_banner", "play/setup-header.png")):
        lines.append(f"const unsigned char {name}[] = {{{numbers((ROOT / path).read_bytes())}}};")
    lines += ["const size_t swd_banner_bytes = sizeof swd_banner;", f"const char swd_controls[] = {{{numbers(controls)},0}};",
              f"const uint32_t swd_boot_bytes = {int(boot['size'])}u;",
              f"const uint8_t swd_boot_sha256[32] = {{{numbers(bytes.fromhex(boot['sha256']))}}};", ""]
    path = work / "assets.c"
    path.write_text("\n".join(lines), encoding="ascii")
    return path


def build_launcher(work, cc, system, tag, cflags, link, *, lenient=False):
    """the start window; the path of the program"""
    work.mkdir(parents=True, exist_ok=True)
    runtime = KIT / "runtime"
    flags = ["-std=c11", "-O2", "-DKR_STANDALONE", "-D_CRT_SECURE_NO_WARNINGS" if os.name == "nt" else "-D_DEFAULT_SOURCE",
             "-I", ROOT / "launcher", "-I", runtime / "include", "-I", runtime / "src", "-I", runtime / "play", *CHD_FLAGS, *cflags]
    strict = ["-w"] if lenient else ["-Wall", "-Wextra", "-Werror"]
    sources = [(ROOT / "launcher" / name, strict) for name in LAUNCHER]
    sources += [(runtime / name, strict) for name in ("src/kr_disc.c", "src/kr_sha256.c", "play/kr_input.c")]
    sources += [(CHD / "unity.c", CHD_OWN_FLAGS), (assets(work, tag), [])]
    objects = []
    for source, warnings in sources:
        objects.append(work / (source.stem + ".o"))
        subprocess.run([cc, *flags, *warnings, "-c", source, "-o", objects[-1]], cwd=work, check=True, timeout=600)
    program = work / (NAME + system.exe)
    system_flags = gui_flags(cc, work, None) if system.windows else ["-lm"]
    subprocess.run([cc, *objects, *link, *system_flags, "-o", program], cwd=work, check=True, timeout=120)
    return program


def build_player(work, cc, system, cflags, link, jobs, name):
    """the port ("-game"), or the player that translates the program on the disc ("-recompiled"); the path of the program"""
    work.mkdir(parents=True, exist_ok=True)
    program = swd_build.program_args(ROOT, recompiled=name == "-recompiled")
    with tempfile.TemporaryDirectory(dir=work, prefix="player-") as folder:
        subprocess.run([sys.executable, "-B", KIT / "tools/play.py", *program, "--scratch", folder, "--cc", cc,
                        "-j", str(jobs), "--name", NAME, "--disc-name", swd_build.DISC, "--sdl-cflags=" + " ".join(map(quoted, cflags)),
                        "--sdl-libs=" + " ".join(map(quoted, link)), "--discard-intermediates", *["--gui"] * system.windows],
                       cwd=folder, check=True, timeout=2700)
        built, = Path(folder).glob("kr-headless-*/kr_play" + system.exe)
        return Path(shutil.move(built, work / (NAME + name + system.exe)))


def quoted(flag):
    return "'" + str(flag).replace("'", "'\\''") + "'"


def guide(tag, system):
    """QUICKSTART.txt for this system"""
    words = {"version": tag, "program": NAME + system.exe, "setup": NAME + "-Setup" + system.exe}
    lines = []
    for line in (ROOT / "launcher/QUICKSTART.txt").read_text(encoding="utf-8").splitlines():
        for only in ("windows|", "linux|", "macos|"):
            if line.startswith(only):
                line = line[len(only):].removeprefix(" ") if only == system.name + "|" else None
                break
        if line is not None:
            lines.append(line.format(**words).rstrip())
    return ("\r\n" if system.windows else "\n").join(lines + [""])


def own_notice(path):
    """what a source file says of its licence at its end"""
    text = path.read_text(encoding="utf-8").replace("\r\n", "\n")
    if text.count(CHOICE) != 1:
        raise ValueError(f"{path} does not say its licence as it did")
    return text[text.index(CHOICE):].replace("*/", "").rstrip("\n -=") + "\n"


def stage(folder, tag, system, launcher, players, library, sdl_license):
    """the folder as it is unpacked; `players` has the programs by the ends of their names"""
    folder.mkdir(parents=True)
    programs = {NAME: launcher, NAME + "-Setup": launcher, **{NAME + name: path for name, path in players.items()}}
    for name, source in programs.items():
        shutil.copyfile(source, folder / (name + system.exe))
        (folder / (name + system.exe)).chmod(0o755)
    shutil.copyfile(library, folder / library.name)
    (folder / library.name).chmod(0o755 if system.mac else 0o644)
    (folder / "QUICKSTART.txt").write_bytes(guide(tag, system).encode("utf-8"))
    (folder / "VERSION.txt").write_bytes((tag + "\n").encode("ascii"))
    notices = folder / "licenses"
    notices.mkdir()
    for source, name in NOTICES.items():
        shutil.copyfile(ROOT / source, notices / name)
    for source, name in AT_THE_END.items():
        (notices / name).write_text(own_notice(ROOT / source), encoding="utf-8", newline="\n")
    shutil.copyfile(sdl_license, notices / "SDL3.txt")
    if system.mac:                                  # macOS starts nothing that is not signed, if only by itself.
        for path in (library.name, *programs):
            subprocess.run(["codesign", "--force", "--sign", "-", "--timestamp=none", folder / path], check=True)


def pack(folder, archive):
    """the folder as one file, without who made it and when"""
    paths = sorted(path for path in folder.rglob("*") if path.is_file())
    when = (2026, 1, 1, 0, 0, 0)
    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive, "x", zipfile.ZIP_DEFLATED, compresslevel=9) as out:
            for path in paths:
                entry = zipfile.ZipInfo(f"{FOLDER}/{path.relative_to(folder).as_posix()}", when)
                entry.external_attr = (0o100755 if path.suffix == ".exe" else 0o100644) << 16
                out.writestr(entry, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
        return
    with tarfile.open(archive, "x:gz", format=tarfile.PAX_FORMAT) as out:
        for path in paths:
            entry = out.gettarinfo(path, f"{FOLDER}/{path.relative_to(folder).as_posix()}")
            entry.uid = entry.gid = 0
            entry.uname = entry.gname = ""
            entry.mtime = 1767225600
            entry.mode = 0o755 if path.stat().st_mode & 0o111 else 0o644
            with path.open("rb") as data:
                out.addfile(entry, data)


def outside(path):
    path = path.resolve()
    if any(p == ROOT or os.path.lexists(p / ".git") for p in (path, *path.parents)):
        raise ValueError(f"choose a folder outside a source checkout, not {path}")
    path.mkdir(parents=True, exist_ok=True)
    return path


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sdl", type=Path, required=True, help="where SDL3 is installed")
    parser.add_argument("--sdl-license", type=Path, help="its LICENSE.txt, if it is not there")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"), help="GCC or Clang")
    parser.add_argument("-j", "--jobs", type=int, choices=range(1, 9), default=min(4, os.cpu_count() or 1))
    parser.add_argument("--scratch", type=Path, required=True, help="where it is built")
    parser.add_argument("--out", type=Path, required=True, help="where the download goes")
    parser.add_argument("--only-launcher", action="store_true", help="build the start window alone, and say where it is")
    args = parser.parse_args(argv)
    try:
        cc = shutil.which(args.cc)
        if not cc:
            raise ValueError(f"there is no {args.cc}")
        cc = str(Path(cc).absolute())
        system, tag = System(cc), swd_install.source_version(ROOT)
        scratch, out = outside(args.scratch), outside(args.out)
        cflags, link, library = sdl(args.sdl, system)
        if system.mac:
            os.environ.setdefault("MACOSX_DEPLOYMENT_TARGET", OLDEST_MACOS)
        licenses = [args.sdl_license] if args.sdl_license else [args.sdl / "LICENSE.txt", args.sdl / "share/licenses/SDL3/LICENSE.txt"]
        sdl_license = next((path for path in licenses if path.is_file()), None)
        if not sdl_license:
            raise ValueError("say with --sdl-license where the licence of SDL3 is")
        with tempfile.TemporaryDirectory(dir=scratch, prefix="package-") as folder:
            work = Path(folder)
            launcher = build_launcher(work / "launcher", cc, system, tag, cflags, link)
            if args.only_launcher:
                print(shutil.move(launcher, out / launcher.name))
                return 0
            players = {name: build_player(work / "player", cc, system, cflags, link, args.jobs, name) for name in PLAYERS}
            archive = out / f"{NAME}-{tag}-{system.suffix(cc)}"
            archive.unlink(missing_ok=True)
            stage(work / FOLDER, tag, system, launcher, players, library, sdl_license)
            pack(work / FOLDER, archive)
        print(f"{archive}: {archive.stat().st_size:,} bytes")
        return 0
    except (OSError, ValueError, subprocess.SubprocessError, swd_install.InstallError) as exc:
        print(f"OpenDemolition package: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
