"""Tests of the ready-to-play downloads that need no compiler and no SDL3. The rest is seen when one is made (swd_check_package.py)."""

import io
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
KIT = (ROOT / "katana-recomp/tools/play.py").is_file()
if KIT:
    import swd_check_package as check
    import swd_package as package


@unittest.skipUnless(KIT, "needs Katana (git submodule update --init)")
class Package(unittest.TestCase):
    def folder(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        return Path(temp.name).resolve()

    def system(self, name):
        system = package.System("cc")
        system.windows, system.mac, system.name = name == "windows", name == "macos", name
        system.exe = ".exe" if system.windows else ""
        return system

    def test_each_system_has_its_own_guide(self):
        for name, program, other in (("windows", "OpenDemolition-Setup.exe", "xattr"), ("linux", "./OpenDemolition", ".exe"),
                                     ("macos", "xattr", ".exe")):
            text = package.guide("v1.2.3", self.system(name))
            self.assertIn("OpenDemolition v1.2.3", text)
            self.assertIn(program, text)
            self.assertNotIn(other, text)
            self.assertNotRegex(text, r"[{}|]")
            self.assertEqual(text.count("\r\n"), text.count("\n") if name == "windows" else 0)
            self.assertLessEqual(max(map(len, text.splitlines())), 110)

    def test_every_notice_is_there(self):
        for path in package.NOTICES:
            self.assertTrue((ROOT / path).read_bytes(), path)
        for path in package.AT_THE_END:
            text = package.own_notice(ROOT / path)
            self.assertIn("unlicense.org", text)
            self.assertIn("ALTERNATIVE", text)
            self.assertNotIn("*/", text)
        # whatever is built into it: libchdr says itself what it is made of
        parts = (ROOT / "katana-recomp/third_party/libchdr/README.md").read_text(encoding="utf-8")
        self.assertEqual(len(re.findall(r"^\| .*Licence|^\| .* \| .* \| .*\|$", parts, re.M)), 6)

    def test_what_is_built_in(self):
        text = package.assets(self.folder(), "v1.2.3").read_text(encoding="ascii")
        self.assertIn('swd_version[] = "v1.2.3"', text)
        self.assertIn("swd_boot_bytes = 3813220u", text)
        self.assertIn("swd_boot_sha256[32] = {90,46,70,231,", text)
        banner = re.search(r"swd_banner\[\] = \{([\d,]+)\}", text)[1]
        self.assertEqual(bytes(map(int, banner.split(","))), (ROOT / "play/setup-header.png").read_bytes())
        controls = bytes(map(int, re.search(r"swd_controls\[\] = \{([\d,]+)\}", text)[1].split(",")))
        self.assertEqual(controls[:-1].decode(), (ROOT / "play/controls.txt").read_text(encoding="utf-8"))

    def staged(self, name):
        """a download of files that only have the right names"""
        folder = self.folder() / package.FOLDER
        for path, starts in check.contents(name).items():
            (folder / path).parent.mkdir(parents=True, exist_ok=True)
            (folder / path).write_bytes(path.encode())
            (folder / path).chmod(0o755 if starts else 0o644)
        return folder

    @unittest.skipIf(os.name == "nt", "Windows has no permission to start a file")
    def test_packed_and_unpacked(self):
        for name in ("linux", "macos", "windows"):
            folder = self.staged(name)
            archive = folder.parent / ("it.zip" if name == "windows" else "it.tar.gz")
            package.pack(folder, archive)
            new = self.folder()
            self.assertEqual(check.unpack(archive, new), check.contents(name))
            for path in check.contents(name):
                self.assertEqual((new / path).read_bytes(), path.encode())

    def test_nothing_goes_anywhere_else(self):
        for path in ("OpenDemolition/../x", "/x", "Other/x", "OpenDemolition/a//b", "OpenDemolition/con.txt", "OpenDemolition\\x"):
            archive = self.folder() / "it.zip"
            with zipfile.ZipFile(archive, "w") as out:
                entry = zipfile.ZipInfo("x")
                entry.filename = path               # as it is: ZipInfo(path) would change a backslash on Windows
                out.writestr(entry, b"x")
            with self.assertRaises(ValueError, msg=path):
                check.unpack(archive, self.folder())
        archive = self.folder() / "it.tar.gz"
        with tarfile.open(archive, "w:gz") as out:
            link = tarfile.TarInfo("OpenDemolition/x")
            link.type, link.linkname = tarfile.SYMTYPE, "/etc/passwd"
            out.addfile(link, io.BytesIO())
        with self.assertRaises(ValueError):
            check.unpack(archive, self.folder())

    def test_nothing_that_belongs_to_a_player(self):
        # What the start window and the game write must not be in a download: a newer one goes over an older one.
        source = (ROOT / "launcher/start.c").read_text(encoding="utf-8")
        for name in ("disc.txt", "settings.txt", "options.txt", "controls.txt", "controls-before.txt", "saves", "states"):
            self.assertIn(f'"{name}"', source)
            for system in check.SDL3:
                self.assertFalse([path for path in check.contents(system) if path.split("/")[0] == name])

    def test_the_window_asks_for_what_the_game_knows(self):
        player = (ROOT / "katana-recomp/runtime/play/kr_play.c").read_text(encoding="utf-8")
        options = set(re.findall(r'"(--[a-z0-9-]+)"', (ROOT / "launcher/start.c").read_text(encoding="utf-8")))
        its_own = {"--setup", "--quality-4k", "--version", "--arguments", "--check-disc", "--configure", "--bring-over", "--picture"}
        self.assertEqual([option for option in sorted(options - its_own) if f'"{option}"' not in player], [])


CC = shutil.which(os.environ.get("CC", "clang" if os.name == "nt" else "cc"))
if not CC and os.name == "nt" and not os.environ.get("CC"):
    CC = shutil.which(str(Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "LLVM/bin/clang.exe"))


@unittest.skipUnless(KIT and CC, "needs Katana and a C compiler")
class Controls(unittest.TestCase):
    def test_what_the_page_for_the_controls_does_with_the_file(self):
        with tempfile.TemporaryDirectory() as temp:
            exe = Path(temp) / ("controls.exe" if os.name == "nt" else "controls")
            play = ROOT / "katana-recomp/runtime/play"
            subprocess.run([CC, "-std=c11", "-O1", "-D_CRT_SECURE_NO_WARNINGS" if os.name == "nt" else "-D_DEFAULT_SOURCE", "-Wall", "-Wextra",
                            "-Werror", "-UNDEBUG", "-I", ROOT / "launcher", "-I", play, ROOT / "tests/test_launcher_controls.c",
                            play / "kr_input.c", *([] if os.name == "nt" else ["-lm"]), "-o", exe], check=True, timeout=120)
            result = subprocess.run([exe, ROOT / "play/controls.txt"], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
