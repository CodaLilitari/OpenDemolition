"""Check the v0.2.0 updater path in a release ZIP without building a game."""

from io import BytesIO
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import swd_bundle
import swd_release


def make_tar(path, files):
    with tarfile.open(path, "w") as archive:
        for name, data in files.items():
            entry = tarfile.TarInfo(name)
            entry.size = len(data)
            archive.addfile(entry, BytesIO(data))


class BundleTests(unittest.TestCase):
    def test_each_release_s_installer_gets_the_same_build(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            tag = "v0.3.0"
            game, kit = work / "game.tar", work / "kit.tar"
            make_tar(game, {"VERSION.txt": tag.encode(),
                            "tools/swd_bundle_play.py": (ROOT / "tools/swd_bundle_play.py").read_bytes()})
            probe = b"def main(args):\n    print(*args, sep='\\n')\n"
            make_tar(kit, {"tools/play.py": probe})
            root = work / f"OpenDemolition-{tag}-source"
            bundle = work / (root.name + ".zip")
            swd_bundle.package(game, kit, bundle)
            with zipfile.ZipFile(bundle) as archive:
                swd_release._unpack(archive, root)
            scripts = root / "katana-recomp/tools"
            self.assertEqual((scripts / "katana_play.py").read_bytes(), probe)

            def invoke(args):
                return subprocess.check_output([sys.executable, "-B", scripts / "play.py", *args],
                                               text=True, timeout=10).splitlines()

            legacy = ["game.bin", "--name", "OpenDemolition", "--disc-name",
                      "Star Wars: Demolition (Dreamcast US V1.001)", "--gui"]
            flags = ["--overrides", str(root / "native/online-us-v1.001.csv"),
                     "--native", str(root / "native/swd_online.c")]
            lenient = ["--allow-warnings"]
            self.assertEqual(invoke(legacy), legacy + flags + lenient)                       # v0.2.0
            self.assertEqual(invoke(legacy + flags), legacy + flags + lenient)               # v0.3.0
            self.assertEqual(invoke(legacy + lenient + flags), legacy + lenient + flags)     # this one
            self.assertEqual(invoke(legacy + ["--native=custom.c"]), legacy + ["--native=custom.c"] + lenient)
            self.assertEqual(invoke(["game.bin"]), ["game.bin"])
