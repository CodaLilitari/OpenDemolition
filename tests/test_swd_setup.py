"""Disc-free tests for the OpenDemolition launcher. Tk tests need a display."""

import json
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import swd_setup as gui  # noqa: E402


class Preferences(unittest.TestCase):
    def test_missing_or_invalid_settings(self):
        with tempfile.TemporaryDirectory() as folder:
            home = Path(folder)
            defaults = (home / "player", 2, False)
            self.assertEqual(gui.settings(home), defaults)
            for content in ("incomplete", "null", '["bad"]',
                            '{"scale":true,"folder":"relative","fullscreen":"yes"}'):
                (home / "launcher.json").write_text(content, encoding="utf-8")
                self.assertEqual(gui.settings(home), defaults)

    def test_direct_launch_after_setup(self):
        with tempfile.TemporaryDirectory() as folder:
            home = Path(folder)
            player = home / "Local player"
            saved = dict(folder=str(player), scale=3, fullscreen=True)
            (home / "launcher.json").write_text(json.dumps(saved), encoding="utf-8")
            with (mock.patch.object(gui, "data_dir", return_value=home),
                  mock.patch.object(gui.installer, "is_installed", return_value=True),
                  mock.patch.object(gui.subprocess, "Popen") as run,
                  mock.patch.object(sys, "argv", ["OpenDemolition.pyw"])):
                gui.main()
            self.assertEqual(run.call_args.args[0], [gui.installer.player_path(player),
                                                    "--scale", "3", "--fullscreen"])
            self.assertEqual(run.call_args.kwargs["cwd"], player)

    def test_long_name_retains_extension(self):
        text = gui.short_name("A very long filename " * 12 + "game.chd", len, 24)
        self.assertTrue(text.startswith("A very") and text.endswith(".chd"))
        self.assertLessEqual(len(text), 24)


class SetupWindow(unittest.TestCase):
    def setUp(self):
        try:
            import tkinter as tk
        except ImportError:
            self.skipTest("Tk is unavailable")
        try:
            self.root = tk.Tk()
        except tk.TclError as error:
            self.skipTest(f"Tk cannot open a display ({error})")
        self.root.withdraw()
        self.addCleanup(self.root.destroy)
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home = Path(temp.name)
        self.window = gui.Setup(self.root, self.home)

    def test_keyboard_and_picker_cancel(self):
        view = self.window

        def key(name, state=0):
            view.key(SimpleNamespace(keysym=name, state=state))

        key("Tab")
        self.assertEqual(view.focus, "image")
        with mock.patch("tkinter.filedialog.askopenfilename", return_value=""):
            key("Return")
        self.assertIsNone(view.image)
        key("Tab")
        key("Tab")
        key("Left")
        self.assertEqual(view.scale, 1)
        key("Right")
        self.assertEqual(view.scale, 2)
        view.focus = "Windowed"
        key("Right")
        self.assertTrue(view.full)
        view.focus = "settings"
        key("space")
        self.assertIn("compiler", view.targets)
        key("Escape")
        self.assertNotIn("compiler", view.targets)
        self.assertEqual(view.focus, None)
        key("Tab", 1)
        self.assertEqual(view.focus, "start")

    def test_compact_and_full_window(self):
        for width, height in ((640, 490), (864, 620)):
            self.root.winfo_screenwidth = lambda: width + 40
            self.root.winfo_screenheight = lambda: height + 90
            view = gui.Setup(self.root, self.home)
            view.image = Path("very long disc name " * 10 + ".chd")
            for advanced in (False, True):
                view.advanced = advanced
                view.draw()
                for x, y, x2, y2, _ in view.targets.values():
                    self.assertTrue(0 <= x < x2 < width and 0 <= y < y2 < height)
                for item in view.canvas.find_all():
                    if view.canvas.type(item) == "text":
                        x, y, x2, y2 = view.canvas.bbox(item)
                        self.assertTrue(0 <= x < x2 <= width and 0 <= y < y2 <= height)
            view.canvas.destroy()

    def test_manual_update_defaults_to_defer(self):
        v = self.window
        v.toggle_updates()
        self.assertTrue(gui.updates.enabled(self.home))
        v.toggle_updates()
        self.assertFalse(gui.updates.enabled(self.home))
        v.offer(SimpleNamespace(tag="v0.2.0", size=5500000))
        self.assertEqual(v.focus, "later")
        with mock.patch.object(gui.updates, "upgrade") as install, mock.patch.object(gui, "launch") as launch:
            v.key(SimpleNamespace(keysym="Return"))
            self.assertIsNone(v.release)
            install.assert_not_called()
            launch.assert_not_called()

    def test_launch_failure_keeps_current_version(self):
        v = self.window
        v.release = SimpleNamespace(tag="v0.2.0", size=1000000)
        v.busy = True
        v.events.put(("ready", self.home / "new"))
        with mock.patch.object(gui, "launch", side_effect=OSError("Failed")), \
                mock.patch.object(gui.updates, "activate") as activate, mock.patch("tkinter.messagebox.showerror"):
            v.poll()
        activate.assert_not_called()
        self.assertFalse(v.busy)
        self.assertIsNone(v.release)

    def test_failed_worker_can_retry(self):
        view = self.window
        view.busy = True
        with mock.patch.object(gui.installer, "install", side_effect=gui.installer.InstallError("Bad image")):
            view.build()
        with mock.patch("tkinter.messagebox.showerror") as show:
            view.poll()
        self.assertIn("Bad image", show.call_args.args)
        self.assertFalse(view.busy)
        self.assertIn("start", view.targets)
        self.assertFalse((self.home / "launcher.json").exists())


if __name__ == "__main__":
    unittest.main()
