"""A tuned pack must not change source PNGs or retouch an unrelated replacement."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import prepare_hd_pack as pack  # noqa: E402


class Pack(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.origin = Path(temp.name) / "original"
        self.origin.mkdir()
        self.out = self.origin.with_name("copy")
        self.a = self.origin / "128x128-1122334455667788.png"
        self.a.write_bytes(b"version one")
        self.b = self.origin / "artist-000000001234bcde.PNG"
        self.b.write_bytes(b"other art")

    def test_exact_matches_only(self):
        fits = pack.digest(self.a)
        with mock.patch.object(pack, "REVIEWED", {"1122334455667788": ("coverage", fits),
                                                  "000000001234bcde": ("gradient", fits)}):
            (self.origin / "log.txt").write_text("ignore")
            self.assertEqual(pack.prepare(self.origin, self.out), (2, ["kr-coverage-" + self.a.name]))
        self.assertEqual((self.out / ("kr-coverage-" + self.a.name)).read_bytes(), b"version one")
        self.assertEqual(self.a.read_bytes(), b"version one")
        self.assertEqual((self.out / self.b.name).read_bytes(), self.b.read_bytes())
        self.assertEqual(len(list(self.out.iterdir())), 2)

    def test_soft_lights_leave_custom_art_active_and_copy_every_byte(self):
        fits = pack.digest(self.a)
        with mock.patch.object(pack, "SOFT_LIGHTS", {"1122334455667788": fits, "000000001234bcde": fits}):
            self.assertEqual(pack.prepare(self.origin, self.out), (2, [self.a.name + ".off"]))
        self.assertFalse((self.out / self.a.name).exists())
        self.assertEqual((self.out / (self.a.name + ".off")).read_bytes(), self.a.read_bytes())
        self.assertIsNone(pack.NAME.search(self.a.name + ".off"))
        self.assertEqual((self.out / self.b.name).read_bytes(), self.b.read_bytes())

    def test_refuse_nested_git_existing_and_duplicates(self):
        checkout = self.out.with_name("project")
        checkout.mkdir()
        (checkout / ".git").touch()
        for dest in (self.origin, self.origin / "nested", checkout / "nested" / "textures"):
            with self.assertRaises(ValueError):
                pack.prepare(self.origin, dest)
        (self.origin / "1122334455667788.png").write_bytes(b"duplicate")
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            pack.prepare(self.origin, self.out)
        self.assertFalse(self.out.exists())

    def test_partial_copy_not_published(self):
        with mock.patch.object(pack.shutil, "copyfile", side_effect=lambda a, b: b.write_bytes(b"broken")):
            with self.assertRaisesRegex(OSError, "verification"):
                pack.prepare(self.origin, self.out)
        self.assertFalse(self.out.exists())
        self.assertEqual(self.a.read_bytes(), b"version one")


if __name__ == "__main__":
    unittest.main()
