"""Test Android packaging without the SDK, compilers or a disc."""
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import swd_android as build


def elf(machine=183, alignment=16384, address=0, flags=5):
    header = bytearray(120)
    header[:6] = b"\x7fELF\x02\x01"
    struct.pack_into("<HH", header, 16, 3, machine)
    struct.pack_into("<Q", header, 32, 64)
    struct.pack_into("<HH", header, 54, 56, 1)
    struct.pack_into("<IIQQQQQQ", header, 64, 1, flags, 0, address, 0, 120, 120, alignment)
    return header


class Preview(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)

    def test_only_external_output(self):
        self.assertEqual(build.outside(self.folder / "preview"), self.folder.resolve() / "preview")
        repo = self.folder / "other"
        repo.mkdir()
        (repo / ".git").write_text("gitdir: elsewhere", encoding="ascii")
        for path in [ROOT / "android/build", ROOT / "katana-recomp/tmp", repo / "tmp", self.folder / ".git/keys"]:
            with self.subTest(path=path), self.assertRaises(ValueError):
                build.outside(path)

    @unittest.skipIf(os.name == "nt", "creating a symlink can require admin privileges on Windows")
    def test_output_link_to_checkout(self):
        checkout = self.folder / "checkout"
        (checkout / ".git").mkdir(parents=True)
        link = self.folder / "link"
        link.symlink_to(checkout, target_is_directory=True)
        with self.assertRaises(ValueError):
            build.outside(link / "out")

    def test_elf_layout(self):
        path = self.folder / "library.so"
        for data in [elf(), elf(alignment=65536)]:
            path.write_bytes(data)
            build.verify_arm64(path)
        for data in [elf(machine=62), elf(alignment=4096), elf(flags=7),
                     elf(address=16), elf()[:40], elf()[:-1], b""]:
            path.write_bytes(data)
            with self.assertRaises(ValueError):
                build.verify_arm64(path)

    def test_no_unverified_sdl(self):
        path = self.folder / "another.zip"
        path.write_bytes(b"not the pinned archive")
        with self.assertRaisesRegex(ValueError, "official"):
            build.stage_sdl(path, self.folder)
        self.assertEqual([path], list(self.folder.iterdir()))

    def test_offline_manifest(self):
        xml = ET.parse(build.APP / "AndroidManifest.xml").getroot()
        ns = "{http://schemas.android.com/apk/res/android}"
        self.assertEqual(xml.get("package"), build.PACKAGE)
        self.assertFalse(any(e.tag.startswith("uses-permission") for e in xml))
        self.assertEqual(int(xml.find("uses-sdk").get(ns + "minSdkVersion")), build.MIN_SDK)
        self.assertEqual(int(xml.find("uses-sdk").get(ns + "targetSdkVersion")), build.TARGET_SDK)
        app = xml.find("application")
        self.assertEqual(app.get(ns + "allowBackup"), "false")
        self.assertEqual(app.get(ns + "extractNativeLibs"), "true")
        activities = {x.get(ns + "name"): x for x in app.findall("activity")}
        self.assertEqual(activities[".Player"].get(ns + "process"), ":player")
        self.assertEqual(activities[".Player"].get(ns + "exported"), "false")
        self.assertEqual(activities[".Launcher"].get(ns + "exported"), "true")
        self.assertEqual(set(build.APP_CLASSES), {p.stem for p in build.JAVA_SRC.glob("*.java")})

    def test_compiled_manifest(self):
        badge = (f"package: name='{build.PACKAGE}'\nsdkVersion:'28'\ntargetSdkVersion:'36'\n"
                 f"launchable-activity: name='{build.PACKAGE}.Launcher'\n"
                 "uses-gl-es: '0x30000'\nnative-code: 'arm64-v8a'\n")
        build.check_manifest(badge)
        for bad in [badge + "uses-permission: name='android.permission.INTERNET'\n",
                    badge.replace("0x30000", "0x20000"), badge.replace(".Launcher", ".Player")]:
            with self.assertRaisesRegex(ValueError, "offline"):
                build.check_manifest(bad)

    def test_package_uses_only_declared_files(self):
        path = self.folder / "test.apk"
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as apk:
            for name in ["AndroidManifest.xml", "resources.arsc", "classes.dex", "res/drawable/icon.xml",
                         "assets/notices/SDL3.txt", "lib/arm64-v8a/libSDL3.so", "lib/arm64-v8a/libmain.so"]:
                apk.writestr(name, b"test")
            for source, name in build.notices():
                apk.write(source, name)
        build.inspect_apk(path)
        with zipfile.ZipFile(path, "a") as apk:
            apk.writestr("assets/notices/surprise.chd", b"not allowed")
        with self.assertRaisesRegex(ValueError, "unexpected payload"):
            build.inspect_apk(path)


if __name__ == "__main__":
    unittest.main()
