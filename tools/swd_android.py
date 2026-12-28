#!/usr/bin/env python3
"""Build a local Android ARM64 preview from native C and SDL's official Android development ZIP.

Linux host, Python 3.10+, JDK 17+, Android SDK and NDK. No Gradle, network, game files or
recompiler. All artifacts, including the debug keystore, stay outside the checkout.
SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""
import argparse
from dataclasses import dataclass
import hashlib
import io
import os
from pathlib import Path
import re
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

import swd_build


ROOT = Path(__file__).resolve().parents[1]
KATANA = ROOT / "katana-recomp"
APP = ROOT / "android"
ABI = "arm64-v8a"
MIN_SDK = 28
TARGET_SDK = 36
PACKAGE = "io.github.codalilitari.opendemolition"
JAVA_SRC = APP / "src" / PACKAGE.replace(".", "/")
APP_CLASSES = ("Launcher", "PadModel", "Player", "PlayerOptions", "ScreenInsets", "StartupReport", "TouchPad")
CHD_NOTICES = ("LICENSE.txt", "deps/lzma-26.02/LICENSE", "deps/miniz-3.1.2/LICENSE",
               "deps/zstd-1.6.0/LICENSE")
SDL_VERSION = "3.4.22"
SDL_ARCHIVE = f"SDL3-devel-{SDL_VERSION}-android.zip"
SDL_SHA256 = "803fe14168ce74c638b16a1188d845e893cc52f934795af4cd934861907c3907"
APK_NAME = "OpenDemolition-android-arm64-debug.apk"


def notices():
    for project, name in [(ROOT, "OpenDemolition"), (KATANA, "Katana")]:
        for part in ("LICENSE", "LICENSE-ADDENDUM.md", "NOTICE"):
            yield project / part, f"assets/notices/{name}/{part}"
    for part in CHD_NOTICES:
        yield KATANA / "third_party/libchdr" / part, "assets/notices/libchdr/" + part


def outside(path):
    """Check both the spelling the user gave and the final directory."""
    absolute = Path(os.path.abspath(path))
    resolved = path.resolve()
    for name in (absolute, resolved):
        if any(p in (ROOT, KATANA) or p.name.lower() == ".git" or os.path.lexists(p / ".git")
               for p in (name, *name.parents)):
            raise ValueError("choose a build directory outside every source checkout")
    return resolved


def sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def stage_sdl(archive, out):
    """Take just the public headers, Java binding and our ABI from the pinned AAR."""
    if archive.stat().st_size != 16_719_053 or sha(archive) != SDL_SHA256:
        raise ValueError(f"expected the official {SDL_ARCHIVE} with SHA-256 {SDL_SHA256}")
    with zipfile.ZipFile(archive) as package:
        payload = package.read(f"SDL3-{SDL_VERSION}.aar")
        (out / "SDL-LICENSE.txt").write_bytes(package.read("LICENSE.txt"))
    headers = "prefab/modules/SDL3-Headers/include/SDL3/"
    module = f"prefab/modules/SDL3-shared/libs/android.{ABI}"
    with zipfile.ZipFile(io.BytesIO(payload)) as library:
        (out / "classes.jar").write_bytes(library.read("classes.jar"))
        (out / "libSDL3.so").write_bytes(library.read(module + "/libSDL3.so"))
        dest = out / "include" / "SDL3"
        dest.mkdir(parents=True)
        for entry in library.namelist():
            if entry.startswith(headers) and re.fullmatch(r"[\w.-]+\.h", entry[len(headers):]):
                (dest / entry[len(headers):]).write_bytes(library.read(entry))
    if not (dest / "SDL.h").is_file():
        raise ValueError("the SDL3 header directory is incomplete")


def verify_arm64(path):
    """Check CPU, object type and all ELF load segments, including SDL."""
    data = path.read_bytes()
    if len(data) < 64 or data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<HH", data, 16) != (3, 183):
        raise ValueError(f"{path.name} must be an AArch64 shared library")
    table, = struct.unpack_from("<Q", data, 32)
    size, count = struct.unpack_from("<HH", data, 54)
    if size != 56 or table < 64 or table + count * size > len(data):
        raise ValueError(f"{path.name} has an invalid program header table")
    loads = 0
    for index in range(count):
        segment = struct.unpack_from("<IIQQQQQQ", data, table + index * size)
        kind, flags, pos, addr, _, stored, memory, alignment = segment
        if kind != 1:
            continue
        loads += 1
        if (alignment < 16384 or alignment & (alignment - 1) or (pos - addr) % alignment
                or (flags & 3) == 3 or stored > memory or pos + stored > len(data)):
            raise ValueError(f"{path.name} has an incompatible load segment")
    if not loads:
        raise ValueError(f"{path.name} has no load segments")


@dataclass
class Build:
    folder: Path
    ndk: Path

    def run(self, command, timeout=180, *, capture=False, extra=None):
        folder = str(self.folder)
        env = dict(os.environ, TMPDIR=folder, TMP=folder, TEMP=folder,
                   XDG_CACHE_HOME=folder, PYTHONDONTWRITEBYTECODE="1")
        env.update(extra or {})
        return subprocess.run([str(s) for s in command], cwd=self.folder, env=env, check=True,
                              stdin=subprocess.DEVNULL, timeout=timeout,
                              stdout=subprocess.PIPE if capture else None, text=True).stdout

    def test_controls(self):
        src = JAVA_SRC
        tests = self.folder / "host-tests"
        tests.mkdir()
        self.run(["javac", "-encoding", "UTF-8", "--release", "8", "-d", tests,
                  src / "PadModel.java", src / "PlayerOptions.java", src / "StartupReport.java",
                  APP / "tests/PadTest.java"])
        self.run(["java", "-cp", tests, PACKAGE + ".PadTest"])

    def native(self):
        tools = self.ndk / "toolchains/llvm/prebuilt/linux-x86_64/bin"
        cc = tools / f"aarch64-linux-android{MIN_SDK}-clang"
        build = self.folder / "native"
        cflags = ["-fPIC", f"-ffile-prefix-map={ROOT}=.", f"-ffile-prefix-map={self.folder}=build",
                  "-I", str(self.folder / "include")]
        libs = ["-shared", "-Wl,--no-undefined", "-Wl,-soname,libmain.so",
                "-Wl,-z,max-page-size=16384", "-Wl,-z,common-page-size=16384",
                str(self.folder / "libSDL3.so"), "-landroid", "-llog", "-ldl"]
        self.run([sys.executable, "-B", KATANA / "tools/play.py",
                  "--scratch", build, "-j", "1", "--cc", cc,
                  *swd_build.program_args(ROOT), "--name", "OpenDemolition",
                  "--disc-name", swd_build.DISC, "--sdl-cflags=" + shlex.join(cflags),
                  "--sdl-libs=" + shlex.join(libs)], 2400)
        exe, = build.glob("kr-headless-*/kr_play")
        so = self.folder / "libmain.so"
        self.run([tools / "llvm-strip", "--strip-unneeded", "-o", so, exe])
        for lib in [so, self.folder / "libSDL3.so"]:
            verify_arm64(lib)
        exports = self.run([tools / "llvm-nm", "-D", "--defined-only", so], capture=True)
        if not re.search(r" T SDL_main$", exports, re.M) or re.search(r" f_8[cC]", exports):
            raise ValueError("expected a standalone native SDL_main in the Android library")
        print(f"ARM64 player and SDL verified for 16 KiB pages ({so.stat().st_size:,} bytes for the player)")

    def wrap(self, tools, jar, key):
        classes = self.folder / "classes"
        dex = self.folder / "dex"
        classes.mkdir()
        dex.mkdir()
        java = [JAVA_SRC / (name + ".java") for name in APP_CLASSES]
        self.run(["javac", "-encoding", "UTF-8", "-source", "8", "-target", "8",
                  "-bootclasspath", os.pathsep.join([str(jar), str(tools / "core-lambda-stubs.jar")]),
                  "-classpath", "classes.jar", "-d", classes, *java])
        self.run([tools / "d8", "--min-api", MIN_SDK, "--lib", jar, "--output", dex,
                  "--thread-count", "1", "classes.jar", *sorted(classes.rglob("*.class"))])
        self.run([tools / "aapt2", "compile", "--dir", APP / "res", "-o", "res.zip"])
        self.run([tools / "aapt2", "link", "-I", jar, "-o", "package.apk",
                  "--manifest", APP / "AndroidManifest.xml", "res.zip"])
        # SDLActivity locates libmain.so in nativeLibraryDir. Compressed libraries
        # plus extractNativeLibs=true install a real file, including on 16 KiB systems.
        with zipfile.ZipFile(self.folder / "package.apk", "a", zipfile.ZIP_DEFLATED) as archive:
            archive.write(dex / "classes.dex", "classes.dex")
            for lib in ("libmain.so", "libSDL3.so"):
                archive.write(self.folder / lib, f"lib/{ABI}/{lib}")
            archive.write(self.folder / "SDL-LICENSE.txt", "assets/notices/SDL3.txt")
            for path, name in notices():
                archive.write(path, name)
        self.run([tools / "zipalign", "4", "package.apk", "aligned.apk"])
        # This keystore is for personal debug builds only. It stays in the
        # external output folder so successive APKs can upgrade without losing VMUs.
        if key.is_symlink():
            raise ValueError("the local debug keystore cannot be a symbolic link")
        if not key.exists():
            self.run(["keytool", "-genkeypair", "-keystore", key, "-alias", "androiddebugkey",
                      "-storepass", "android", "-keypass", "android", "-keyalg", "RSA",
                      "-keysize", "2048", "-validity", "3650", "-dname", "CN=Android Debug,O=Android,C=US"])
        self.run([tools / "apksigner", "sign", "--ks", key, "--ks-key-alias", "androiddebugkey",
                  "--ks-pass", "pass:android", "--out", APK_NAME, "aligned.apk"])
        self.run([tools / "apksigner", "verify", "--verbose", self.folder / APK_NAME])
        self.run([tools / "zipalign", "-c", "4", APK_NAME])
        apk = self.folder / APK_NAME
        inspect_apk(apk)
        badge = self.run([tools / "aapt2", "dump", "badging", apk], capture=True)
        check_manifest(badge)
        return apk


def check_manifest(badge):
    expected = [f"package: name='{PACKAGE}'", f"launchable-activity: name='{PACKAGE}.Launcher'",
                f"sdkVersion:'{MIN_SDK}'", f"targetSdkVersion:'{TARGET_SDK}'",
                "uses-gl-es: '0x30000'", f"native-code: '{ABI}'"]
    if any(entry not in badge for entry in expected) or "uses-permission" in badge:
        raise ValueError("expected the offline launcher with ES 3 and no requested permissions")


def inspect_apk(apk):
    libs = [f"lib/{ABI}/libSDL3.so", f"lib/{ABI}/libmain.so"]
    required = {"AndroidManifest.xml", "resources.arsc", "classes.dex", "res/drawable/icon.xml",
                *libs, "assets/notices/SDL3.txt", *(name for _, name in notices())}
    with zipfile.ZipFile(apk) as z:
        names = set(z.namelist())
        if not required.issubset(names) or len(names) != len(z.namelist()) or z.testzip() is not None:
            raise ValueError("APK has missing, duplicate or damaged entries")
        for name in names - required:
            if not re.fullmatch(r"META-INF/(MANIFEST\.MF|[A-Z0-9_-]+\.(SF|RSA))", name):
                raise ValueError(f"unexpected payload in APK: {name}")
        for lib in libs:
            if z.getinfo(lib).compress_type != zipfile.ZIP_DEFLATED:
                raise ValueError("native libraries must be compressed for extraction")
        for path, name in notices():
            if z.read(name) != path.read_bytes():
                raise ValueError(f"wrong notice in APK: {name}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--scratch", type=Path, required=True, help="external output and local signing directory")
    p.add_argument("--sdl", type=Path, required=True, help=SDL_ARCHIVE)
    p.add_argument("--sdk", default=os.environ.get("ANDROID_HOME"), type=Path)
    p.add_argument("--ndk", default=os.environ.get("ANDROID_NDK_HOME"), type=Path)
    p.add_argument("--build-tools", default="34.0.0", help="installed Android build-tools version")
    p.add_argument("--platform-jar", type=Path, help="Android platform android.jar (default android-36)")
    args = p.parse_args()
    if not sys.platform.startswith("linux") or not args.sdk or not args.ndk:
        p.error("use Linux with --sdk and --ndk or ANDROID_HOME and ANDROID_NDK_HOME")
    if not re.fullmatch(r"\d+\.\d+\.\d+", args.build_tools):
        p.error("--build-tools takes an SDK version, e.g. 34.0.0")
    sdk, ndk = args.sdk.resolve(), args.ndk.resolve()
    tools = sdk / "build-tools" / args.build_tools
    jar = (args.platform_jar or sdk / f"platforms/android-{TARGET_SDK}/android.jar").resolve()
    binaries = [tools / k for k in ("aapt2", "d8", "apksigner", "zipalign", "core-lambda-stubs.jar")]
    for path in [*binaries, jar, args.sdl, ndk / "source.properties"]:
        if not path.is_file():
            p.error(f"missing dependency: {path}")
    for name in ("java", "javac", "keytool"):
        if not shutil.which(name):
            p.error(f"put the JDK on PATH (missing {name})")
    output = outside(args.scratch)
    output.mkdir(parents=True, exist_ok=True)
    key = output / "android-debug.keystore"
    folder = Path(tempfile.mkdtemp(prefix="android-", dir=output))
    print(f"Local Android build in {folder}", flush=True)
    stage_sdl(args.sdl, folder)
    build = Build(folder, ndk)
    build.test_controls()
    build.native()
    apk = build.wrap(tools, jar, key)
    print(f"APK: {apk}\nSHA-256: {sha(apk)}")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.TimeoutExpired, subprocess.CalledProcessError) as error:
        sys.exit(f"Android build failed: {error}")
