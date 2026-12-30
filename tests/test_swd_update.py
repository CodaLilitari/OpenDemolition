"""Exercise release checks and side-by-side updates without a network or game build.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import swd_update as update  # noqa: E402


class Update(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name).resolve()
        self.home = root / "launcher data"
        self.old = root / "original player"
        self.image = root / "disc image.chd"
        self.image.write_bytes(b"synthetic disc")
        self.sdk = root / "SDL SDK"
        self.progress = []
        self.release = update.releases.Release("v0.10.0", 100, "sha256:" + "a" * 64)
        self.dest = self.home / "versions" / self.release.tag
        self.bundle = root / "bundle"
        self.bundle.mkdir()
        self.patch(update.installer, "ROOT", new=self.bundle)
        self.latest = self.patch(update.releases, "latest", return_value=self.release)
        self.fetch = self.patch(update.releases, "fetch_source", side_effect=self.source)
        self.install = self.patch(update.installer, "install", side_effect=self.build)

    def patch(self, target, name, **kwargs):
        patch = mock.patch.object(target, name, **kwargs)
        self.addCleanup(patch.stop)
        return patch.start()

    def test_version_precedence(self):
        self.assertEqual(update.current(self.old), update.BASE)
        (self.bundle / "VERSION.txt").write_text("v0.2.0\n", encoding="ascii")
        self.assertEqual(update.current(self.old), "v0.2.0")
        self.old.mkdir()
        update.installer.player_path(self.old).touch()
        self.assertEqual(update.current(self.old), update.BASE)
        marker = self.old / update.VERSION
        marker.write_text("v0.9.0\n", encoding="ascii")
        self.assertEqual(update.current(self.old), "v0.9.0")
        marker.write_text("invalid", encoding="ascii")
        with self.assertRaises(ValueError):
            update.check(self.home, self.old, force=True)
        self.latest.assert_not_called()

    def test_default_off_and_manual_check_does_not_opt_in(self):
        self.assertIsNone(update.check(self.home, self.old))
        self.assertFalse(self.home.exists())
        self.latest.assert_not_called()
        for _ in range(2):
            self.assertEqual(update.check(self.home, self.old, force=True), self.release)
        self.assertFalse(update.enabled(self.home))
        self.assertIsNone(update.check(self.home, self.old))
        self.assertEqual(self.latest.call_count, 2)
        self.fetch.assert_not_called()

    def test_opt_in_checks_once_per_day_even_if_current(self):
        update.enable(self.home, True)
        self.assertTrue(update.enabled(self.home))
        self.latest.return_value = None
        self.assertIsNone(update.check(self.home, self.old))
        self.latest.assert_called_once_with(update.BASE)
        stamp = self.home / "last-update-check"
        then = stamp.stat().st_mtime
        self.latest.return_value = self.release
        with mock.patch.object(update.time, "time", return_value=then + 86399):
            self.assertIsNone(update.check(self.home, self.old))
            self.assertEqual(stamp.stat().st_mtime, then)
        self.latest.assert_called_once()
        with mock.patch.object(update.time, "time", return_value=then + 86400):
            self.assertEqual(update.check(self.home, self.old), self.release)
        update.enable(self.home, False)
        os.utime(stamp, (1_600_000_000, 1_600_000_000))
        self.assertIsNone(update.check(self.home, self.old))
        self.assertEqual(self.latest.call_count, 2)
        self.fetch.assert_not_called()

    def test_failed_check_can_retry(self):
        update.enable(self.home, True)
        self.latest.side_effect = [TimeoutError(), self.release]
        with self.assertRaises(TimeoutError):
            update.check(self.home, self.old)
        self.assertFalse((self.home / "last-update-check").exists())
        self.assertEqual(update.check(self.home, self.old), self.release)

    def test_settings_survive_failed_activation(self):
        self.assertEqual(update.preferences(self.home), {})
        self.home.mkdir()
        for invalid in ("{", "null", "[]"):
            (self.home / "launcher.json").write_text(invalid, encoding="utf-8")
            self.assertEqual(update.preferences(self.home), {})
        update.activate(self.home, self.old, 3, True, self.sdk, "gcc")
        expected = dict(folder=str(self.old), scale=3, fullscreen=True, sdl=str(self.sdk), cc="gcc")
        self.assertEqual(update.preferences(self.home), expected)
        with mock.patch.object(Path, "replace", side_effect=PermissionError()), self.assertRaises(OSError):
            update.activate(self.home, self.dest, 2, False, None, None)
        self.assertEqual(update.preferences(self.home), expected)
        self.assertFalse(list(self.home.glob("settings-*")))

    def player(self, folder, content):
        # Exercise the installer's real readiness check without executing this placeholder.
        folder.mkdir()
        (folder / "saves").mkdir()
        (folder / "states").mkdir()
        (folder / update.installer.MARKER).write_bytes(update.installer.IDENTITY.encode())
        (folder / "disc.txt").write_text(str(self.image) + "\n", encoding="utf-8")
        (folder / "controls.txt").write_bytes(b"default bindings")
        (folder / "options.txt").write_bytes(b"default options")
        exe = update.installer.player_path(folder)
        exe.write_bytes(content)
        exe.chmod(0o755)
        if update.installer.WINDOWS:
            (folder / "SDL3.dll").write_bytes(b"placeholder")
        return exe

    def source(self, release, work):
        self.assertEqual(release, self.release)
        self.assertEqual(work.parent, self.dest.parent)
        self.assertFalse(list(work.iterdir()))
        source = work / release.name.removesuffix(".zip")
        for name in ("OpenDemolition.pyw", "tools/swd_install.py", "tools/swd_setup.py",
                     "tools/swd_update.py", "tools/swd_release.py", "katana-recomp/tools/play.py",
                     "katana-recomp/tools/dcdisc.py", "data/known-files.json", "play/controls.txt"):
            path = source / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
        (source / "VERSION.txt").write_text(release.tag + "\n", encoding="ascii")
        return source

    def build(self, image, folder, sdl, cc, progress, *, source, both):
        self.assertEqual((image, sdl, cc), (self.image, self.sdk, "gcc"))
        self.both = both
        self.assertEqual(source, folder.parent / self.release.name.removesuffix(".zip"))
        self.assertTrue((source / "OpenDemolition.pyw").is_file())
        self.assertFalse(self.dest.exists())
        progress("Synthetic build")
        return self.player(folder, b"new player")

    def existing_player(self):
        self.player(self.old, b"old player")
        (self.old / update.VERSION).write_text("v0.9.0", encoding="ascii")
        for name in ("saves/A1.bin", "saves/B1.bin", "controls.txt", "options.txt",
                     "states/quick.state", "saves/unrelated.txt"):
            (self.old / name).write_bytes(name.encode())
        update.activate(self.home, self.old, 3, True, self.sdk, "gcc")
        self.before = self.snapshot()

    def snapshot(self):
        return {p.relative_to(self.old): p.read_bytes() for p in self.old.rglob("*") if p.is_file()}

    def upgrade(self, **more):
        return update.upgrade(self.home, self.old, self.release, self.sdk, "gcc", self.progress.append, **more)

    def assert_preserved(self):
        self.assertEqual(self.snapshot(), self.before)
        self.assertEqual(update.preferences(self.home),
                         dict(folder=str(self.old), scale=3, fullscreen=True, sdl=str(self.sdk), cc="gcc"))
        self.assertEqual(self.image.read_bytes(), b"synthetic disc")
        self.assertFalse(list(self.dest.parent.glob("update-*")))

    def test_side_by_side_upgrade_requires_separate_activation(self):
        self.existing_player()
        update.enable(self.home, True)
        player = self.upgrade()
        self.assertFalse(self.both)
        self.fetch.assert_called_once()
        self.install.assert_called_once()
        self.assertIn("Synthetic build", self.progress)
        self.assert_preserved()
        self.assertEqual(player, self.dest / "player")
        self.assertTrue((self.dest / "source/OpenDemolition.pyw").is_file())
        self.assertTrue(update.installer.is_installed(player))
        self.assertEqual(update.installer.player_path(player).read_bytes(), b"new player")
        self.assertEqual(update.current(player), self.release.tag)
        for name in ("saves/A1.bin", "saves/B1.bin", "controls.txt", "options.txt"):
            self.assertEqual((player / name).read_bytes(), name.encode())
        for name in ("states/quick.state", "saves/unrelated.txt"):
            self.assertFalse((player / name).exists())
        update.activate(self.home, player, 3, True, self.sdk, "gcc")
        self.assertEqual(update.preferences(self.home)["folder"], str(player))
        self.assertTrue(update.enabled(self.home))

    def test_the_recompiled_player_is_updated_with_the_other(self):
        self.existing_player()
        self.upgrade(both=True)
        self.assertTrue(self.both)

    def test_preflight_rejections_do_not_download(self):
        with self.assertRaises(ValueError):
            self.upgrade()
        self.existing_player()
        for tag in ("v0.9.0", "v0.8.0"):
            with self.assertRaises(ValueError):
                update.upgrade(self.home, self.old, mock.Mock(tag=tag), None, None, self.progress.append)
        self.dest.mkdir(parents=True)
        (self.dest / "existing").touch()
        with self.assertRaises(FileExistsError):
            self.upgrade()
        self.assertTrue((self.dest / "existing").exists())
        self.fetch.assert_not_called()
        self.assert_preserved()

    def test_interrupted_fetch_discards_partial_download(self):
        self.existing_player()

        def interrupted(release, work):
            (work / release.name).write_bytes(b"partial ZIP")
            raise TimeoutError()

        self.fetch.side_effect = interrupted
        with self.assertRaises(TimeoutError):
            self.upgrade()
        self.install.assert_not_called()
        self.assertFalse(self.dest.exists())
        self.assert_preserved()

    def test_incomplete_or_mismatched_source_cannot_build(self):
        self.existing_player()
        for missing in (True, False):
            def invalid(release, work):
                source = self.source(release, work)
                if missing:
                    (source / "OpenDemolition.pyw").unlink()
                else:
                    (source / "VERSION.txt").write_text("v0.2.0", encoding="ascii")
                return source

            self.fetch.side_effect = invalid
            with self.assertRaises(ValueError):
                self.upgrade()
            self.assertFalse(self.dest.exists())
            self.assert_preserved()
        self.install.assert_not_called()

    def test_failed_build_keeps_diagnostics_and_discards_staging(self):
        self.existing_player()

        def fail(image, folder, *args, **kwargs):
            folder.mkdir()
            (folder / "setup.log").write_bytes(b"compiler failed")
            raise update.installer.InstallError("failed")

        self.install.side_effect = fail
        with self.assertRaisesRegex(update.installer.InstallError, "last-update-build"):
            self.upgrade()
        self.assertEqual((self.home / "last-update-build.log").read_bytes(), b"compiler failed")
        self.assertFalse(self.dest.exists())
        self.assert_preserved()

    def test_save_copy_failure_discards_partial_player(self):
        self.existing_player()
        copy = update.shutil.copyfile

        def fail_save(path, target):
            if path.name == "A1.bin":
                raise PermissionError("VMU in use")
            return copy(path, target)

        with mock.patch.object(update.shutil, "copyfile", fail_save), self.assertRaisesRegex(OSError, "VMU"):
            self.upgrade()
        self.assertFalse(self.dest.exists())
        self.assert_preserved()

    def test_incomplete_player_and_failed_publish_keep_old_install(self):
        self.existing_player()
        self.install.side_effect = lambda image, folder, *a, **kw: self.player(folder, b"")
        with self.assertRaisesRegex(ValueError, "incomplete"):
            self.upgrade()
        self.assertFalse(self.dest.exists())
        self.assert_preserved()

        rename = Path.rename

        def fail_player(path, target):
            if target == self.dest / "player":
                raise PermissionError("simulated failure after source move")
            return rename(path, target)

        self.install.side_effect = self.build
        with mock.patch.object(Path, "rename", fail_player), self.assertRaises(PermissionError):
            self.upgrade()
        self.assertFalse(self.dest.exists())
        self.assert_preserved()


if __name__ == "__main__":
    unittest.main()
