"""Check the updater paths of installed releases in a release ZIP without building a game."""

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
            work = Path(tmp).resolve()
            tag = "v0.3.0"
            game, kit = work / "game.tar", work / "kit.tar"
            code = sorted(path.name for path in (ROOT / "port").glob("*.c"))
            self.assertGreater(len(code), 1)
            make_tar(game, {"VERSION.txt": tag.encode(),
                            "tools/swd_bundle_play.py": (ROOT / "tools/swd_bundle_play.py").read_bytes(),
                            "native/player.csv": (ROOT / "native/player.csv").read_bytes(),
                            "native/waits-us-v1.001.txt": (ROOT / "native/waits-us-v1.001.txt").read_bytes(),
                            **{f"port/{name}": b"" for name in ("notes.h", *code)}})
            probe = b"def main(args):\n    print(*args, sep='\\n')\n"
            make_tar(kit, {"tools/play.py": probe})
            root = work / f"OpenDemolition-{tag}-source"
            bundle = work / (root.name + ".zip")
            swd_bundle.package(game, kit, bundle)
            with zipfile.ZipFile(bundle) as archive:
                swd_release._unpack(archive, root)
            scripts = root / "katana-recomp/tools"
            self.assertEqual((scripts / "katana_play.py").read_bytes(), probe)
            subprocess.run([sys.executable, "-B", "-c",
                            "import play, katana_play\nassert play is katana_play"],
                           cwd=scripts, timeout=15, check=True)

            def invoke(args):
                return subprocess.check_output([sys.executable, "-B", scripts / "play.py", *args],
                                               text=True, timeout=10).splitlines()

            legacy = ["game.bin", "--name", "OpenDemolition", "--disc-name",
                      "Star Wars: Demolition (Dreamcast US V1.001)", "--gui"]
            menu, pad = ([flag for pair in (("--overrides", f"{name}-us-v1.001.csv"), ("--native", f"swd_{name}.c"))
                          for flag in (pair[0], str(root / "native" / pair[1]))] for name in ("online", "pad"))
            port = ["--overrides", str(root / "native/port-us-v1.001.csv")]
            port += [arg for name in code for arg in ("--native", str(root / "port" / name))]
            port += ["--waits", str(root / "native/waits-us-v1.001.txt"),
                     "--define", "KR_FRAME_CLOCK", "--define", "KR_PATIENCE=KR_CPU_HZ"]
            lenient = ["--allow-warnings"]
            self.assertEqual(invoke(legacy), legacy + menu + pad + port + lenient)                  # v0.2.0
            self.assertEqual(invoke(legacy + menu), legacy + menu + pad + port + lenient)           # v0.3.0
            self.assertEqual(invoke(legacy + menu + lenient), legacy + menu + lenient + pad + port)     # v0.3.1
            self.assertEqual(invoke(legacy + menu + pad + lenient), legacy + menu + pad + lenient + port)   # v0.4.0
            whole = legacy + menu + pad + port + lenient                                                # this one
            self.assertEqual(invoke(whole), whole)
            for own in (["--native=custom.c"], ["--native", "custom.c"], menu + ["--native", "custom.c"]):
                self.assertEqual(invoke(legacy + own), legacy + own + lenient)
            self.assertEqual(invoke(["game.bin"]), ["game.bin"])
