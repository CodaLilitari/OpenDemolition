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
    def test_separate_profile_shows_its_actual_folder(self):
        with tempfile.TemporaryDirectory() as path:
            folder = Path(path) / "player"
            with mock.patch.object(gui, "data_dir", return_value=Path(path) / "elsewhere"):
                self.assertEqual(gui.folder_label(folder), str(folder))

    def test_setup_distinguishes_the_players_without_starting_them(self):
        with tempfile.TemporaryDirectory() as path, mock.patch.object(gui.subprocess, "Popen") as run:
            folder = Path(path)
            exe = gui.installer.player_path(folder)
            self.assertIn("native C player", gui.player_note(folder, False))
            for data, expected in ((b"", "existing player"), (b"quick.state\0", "existing player"),
                                   (b"quick-native.state\0", "Native C player"),
                                   (b"OpenDemolition Reference\0", "Recompiled reference")):
                exe.write_bytes(data)
                self.assertIn(expected, gui.player_note(folder, True))
            run.assert_not_called()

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

    def test_one_launch_uses_native_quality_and_preserves_the_selected_player(self):
        with tempfile.TemporaryDirectory() as path:
            home = Path(path)
            player = home / "player"
            saved = dict(wide=True, recompiled=True, surface=8, msaa=2, audio=True, ramp=True, preload=True)
            gui.updates.activate(home, player, 3, True, None, None, saved)
            before = (home / "launcher.json").read_bytes()
            with (mock.patch.object(gui.installer, "is_installed", return_value=True),
                  mock.patch.object(gui.updates, "check", return_value=None),
                  mock.patch.object(gui, "check_player"), mock.patch.object(gui.subprocess, "Popen") as run):
                gui.main(["--data-dir", path, "--quality-4k"])
                self.assertEqual(run.call_args.args[0], [gui.installer.player_path(player), "--scale", "8", "--fullscreen",
                    "--aspect", "window", "--msaa", "4", "--surface-filter", "16", "--hd-picture", "--linear-light",
                    "--sharpen", "20", "--4k-cinematics", "--hd-audio", "--ramp", "2", "--preload-chd"])
                gui.main(["--data-dir", path])
                self.assertEqual(run.call_args.args[0], [gui.installer.recompiled_path(player), "--scale", "3", "--fullscreen",
                    "--msaa", "2", "--hd-audio", "--ramp", "2", "--preload-chd"])
                gui.main(["--data-dir", path, "--native"])
                self.assertIn("--surface-filter", run.call_args.args[0])
                gui.main(["--data-dir", path, "--recomp"])
                self.assertEqual(run.call_args.args[0][0], gui.installer.recompiled_path(player))
            self.assertEqual((home / "launcher.json").read_bytes(), before)

    def test_native_graphics_preferences_and_old_players(self):
        with tempfile.TemporaryDirectory() as path:
            home = Path(path)
            gui.updates.activate(home, home, 8, False, None, None, dict(surface=16, sharpen=20, linear=True))
            opts = gui.enhancements(home)
            self.assertEqual(gui.settings(home)[1], 8)
            self.assertEqual(opts, dict(surface=16, sharpen=20, linear=True, picture=True))
            exe = gui.installer.player_path(home)
            exe.write_bytes(b"old\0--hd-picture\0")
            with self.assertRaises(OSError):
                gui.check_player(exe, opts)
            exe.write_bytes(b"--surface-filter\0--hd-picture\0--linear-light\0--sharpen\0")
            gui.check_player(exe, opts)
            for bad in (True, -1, 3, 256, 20.0, "4", [2]):
                gui.updates.activate(home, home, 9, False, None, None, dict(surface=bad, sharpen=bad, linear="yes"))
                self.assertEqual(gui.settings(home)[1], 2)
                self.assertEqual(gui.enhancements(home), {})

    def test_movie_resolution_and_player_compatibility(self):
        with tempfile.TemporaryDirectory() as folder:
            home = Path(folder)
            exe = gui.installer.player_path(home)
            exe.write_bytes(b"old\0--hd-picture\0--hd-cinematics\0--4k-cinematics-other\0")
            for value, flag in [(1080, "--hd-cinematics"), (2160, "--4k-cinematics")]:
                gui.updates.activate(home, home, 2, False, None, None, dict(cinematics=value))
                opts = gui.enhancements(home)
                self.assertEqual(opts, {"cinematics": value})
                self.assertEqual(gui.enhancement_args(opts), [flag])
                if value == 2160:
                    with self.assertRaises(OSError):
                        gui.check_player(exe, opts)
                    with exe.open("ab") as handle:
                        handle.write(b"--4k-cinematics\0")
                gui.check_player(exe, opts)
            for invalid in ("2160", 1080.0, True, None, 0, 720, 4320, [1080]):
                gui.updates.activate(home, home, 2, False, None, None, dict(cinematics=invalid))
                self.assertEqual(gui.enhancements(home), {})

    def test_optional_controls_are_independent_and_persist(self):
        with tempfile.TemporaryDirectory() as folder:
            home = Path(folder)
            player = home / "player"
            pack = home / "HD pack"
            player.mkdir()
            pack.mkdir()
            exe = gui.installer.player_path(player)
            exe.write_bytes(b"demo\0--aspect\0--hd-audio\0--hd-picture\0--msaa\0--textures\0--ramp\0--preload-chd\0")
            options = dict(wide=True, audio=True, picture=True, pack=str(pack), textures=True, msaa=4, ramp=True, preload=True)
            gui.updates.activate(home, player, 3, False, None, None, options)
            self.assertEqual(gui.enhancements(home), options)
            resident = dict(options, resident=True)
            self.assertIn("--preload-textures", gui.enhancement_args(resident))
            with self.assertRaises(OSError):
                gui.check_player(exe, resident)
            with exe.open("ab") as handle:
                handle.write(b"--preload-textures\0")
            gui.check_player(exe, resident)
            with (mock.patch.object(gui.installer, "is_installed", return_value=True),
                  mock.patch.object(gui.subprocess, "Popen") as run):
                gui.main(["--data-dir", str(home)])
            self.assertEqual(run.call_args.args[0], [exe, "--scale", "3", "--aspect", "window", "--textures", str(pack),
                                                     "--msaa", "4", "--hd-picture", "--hd-audio", "--ramp", "2",
                                                     "--preload-chd"])
            pack.rmdir()
            self.assertEqual(gui.enhancement_args(gui.enhancements(home)),
                             ["--aspect", "window", "--msaa", "4", "--hd-picture", "--hd-audio", "--ramp", "2", "--preload-chd"])
            gui.updates.activate(home, player, 3, False, None, None, {"pack": str(pack)})
            self.assertEqual(gui.enhancement_args(gui.enhancements(home)), [])

    def test_the_recompiled_player_is_another_program_and_never_wide(self):
        with tempfile.TemporaryDirectory() as folder:
            home = Path(folder)
            options = dict(recompiled=True, wide=True, ramp=True)
            gui.updates.activate(home, home, 2, True, None, None, options)
            self.assertEqual(gui.enhancements(home), options)
            exe = gui.installer.recompiled_path(home)
            self.assertNotEqual(exe, gui.installer.player_path(home))
            gui.installer.player_path(home).write_bytes(b"the port\0--ramp\0")
            with mock.patch.object(gui.subprocess, "Popen") as run:
                with self.assertRaises(OSError):                # It is not there yet, and the port does not stand in for it.
                    gui.launch(home, 2, True, options)
                run.assert_not_called()
                exe.write_bytes(b"recompiled\0--ramp\0")
                gui.launch(home, 2, True, options)
            self.assertEqual(run.call_args.args[0], [exe, "--scale", "2", "--fullscreen", "--ramp", "2"])
            gui.updates.activate(home, home, 2, True, None, None, dict(options, recompiled="yes"))
            self.assertEqual(gui.enhancements(home), dict(wide=True, ramp=True))

    def test_invalid_options_and_legacy_player(self):
        with tempfile.TemporaryDirectory() as folder:
            home = Path(folder)
            for text in (None, ["--bad"], "bad", dict(textures=True, pack="relative", msaa="2",
                                                       ramp=1, picture="yes", audio=False),
                         dict(textures=True, pack=str(home) + "\x00", msaa=16)):
                (home / "launcher.json").write_text(json.dumps(dict(enhancements=text)), encoding="utf-8")
                self.assertEqual(gui.enhancements(home), {})
            exe = gui.installer.player_path(home)
            exe.write_bytes(b"old\0--msaa\0--hd-audio-other\0")
            gui.check_player(exe, dict(msaa=2))
            with mock.patch.object(gui.subprocess, "Popen") as run:
                with self.assertRaisesRegex(OSError, "predates"):
                    gui.launch(home, 2, False, dict(audio=True))
                run.assert_not_called()
            exe.write_bytes(b"")
            with self.assertRaises(OSError):
                gui.check_player(exe, dict(picture=True))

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
        view.focus = "4:3"
        key("Right")
        self.assertEqual((view.options, view.focus), ({"wide": True}, "Widescreen"))
        key("Left")
        self.assertFalse(view.options)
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

    def test_enhancement_keyboard(self):
        view = self.window

        def key(target, button="Return"):
            view.focus = target
            view.key(SimpleNamespace(keysym=button, state=0))

        key("enhancements")
        self.assertTrue(view.enhancing)
        with mock.patch("tkinter.filedialog.askdirectory", return_value=""):
            key("textures")
        self.assertFalse(view.options)
        with mock.patch("tkinter.filedialog.askdirectory", return_value=str(self.home)):
            key("pack")
        key("textures")
        self.assertTrue(view.options["resident"])
        key("textures")
        self.assertEqual(view.options, dict(pack=str(self.home)))
        key("textures")
        for value in (2, 4, 8, 0):
            key("msaa", "space")
            self.assertEqual(view.options.get("msaa", 0), value)
        for value in (1080, 2160, 0):
            key("cinematics", "space")
            self.assertEqual(view.options.get("cinematics", 0), value)
        key("audio")
        key("picture")
        key("ramp")
        key("preload")
        self.assertEqual(view.options, dict(pack=str(self.home), textures=True, audio=True, picture=True, ramp=True,
                                            preload=True))
        view.options.update(wide=True, recompiled=True)
        key("defaults")
        self.assertEqual(view.options, {"pack": str(self.home), "wide": True, "recompiled": True})
        key("start", "Escape")
        self.assertIn("enhancements", view.targets)
        self.assertFalse(view.enhancing)

    def test_native_filters_and_temporary_preset(self):
        view = self.window
        view.show_enhancements()
        for key in ("surface", "linear", "sharpen", "quality"):
            self.assertIn(key, view.targets)
            view.focus = key
            view.key(SimpleNamespace(keysym="Return", state=0))
        self.assertEqual(view.options, dict(surface=2, linear=True, sharpen=10, picture=True))
        self.assertEqual(view.render_scale(), 8)
        self.assertEqual(view.launch_options(), gui.QUALITY)
        view.quality()
        self.assertEqual(view.render_scale(), 2)
        view.change("picture")
        self.assertEqual(view.options, dict(surface=2))
        view.quality()
        view.defaults()
        self.assertFalse(view.quality_once)
        self.assertFalse(view.options)
        view.show_enhancements()
        view.program(1)
        view.show_enhancements()
        for key in ("surface", "linear", "sharpen", "quality"):
            self.assertNotIn(key, view.targets)

    def test_compact_and_full_window(self):
        for width, height in ((640, 528), (864, 620), (864, 702)):
            self.root.winfo_screenwidth = lambda: width + 40
            self.root.winfo_screenheight = lambda: height + 90
            view = gui.Setup(self.root, self.home)
            view.image = Path("very long disc name " * 10 + ".chd")
            for view.advanced, view.enhancing in ((False, False), (True, False), (False, True)):
                view.draw()
                for x, y, x2, y2, _ in view.targets.values():
                    self.assertTrue(0 <= x < x2 < width and 0 <= y < y2 < height)
                boxes = []
                for item in view.canvas.find_all():
                    if view.canvas.type(item) == "text":
                        x, y, x2, y2 = view.canvas.bbox(item)
                        self.assertTrue(0 <= x < x2 <= width and 0 <= y < y2 <= height)
                        if view.enhancing:
                            for a, b, c, d in boxes:
                                self.assertTrue(x >= c or x2 <= a or y >= d or y2 <= b)
                            boxes.append((x, y, x2, y2))
            view.canvas.destroy()

    def test_which_game(self):
        view = self.window
        view.options["wide"] = True

        def key(name, target):
            view.focus = target
            view.key(SimpleNamespace(keysym=name, state=0))

        key("Right", "Native port")
        self.assertEqual((view.options, view.focus), ({"wide": True, "recompiled": True}, "Recompiled"))
        self.assertFalse(gui.is_wide(view.options))
        key("Return", "4:3")                                        # It is 4:3 anyway.
        view.options["wide"] = True
        key("Return", "Widescreen")
        self.assertIn("native port", view.error)
        key("Left", "Recompiled")
        self.assertEqual((view.options, view.focus, view.error), ({"wide": True}, "Native port", ""))
        self.assertTrue(gui.is_wide(view.options))

    def test_the_chosen_player_is_built_once(self):
        view = self.window
        folder = view.folder
        folder.mkdir()
        view.installed = True
        gui.installer.player_path(folder).write_bytes(b"the port")
        self.assertTrue(view.ready())
        view.program(1)
        self.assertFalse(view.ready())
        with mock.patch.object(gui.installer, "install") as install:
            view.build()
            self.assertIs(install.call_args.kwargs["both"], True)
            view.program(0)
            view.build()
            self.assertIs(install.call_args.kwargs["both"], False)
        gui.installer.recompiled_path(folder).write_bytes(b"recompiled")
        view.program(1)
        self.assertTrue(view.ready())
        self.assertTrue(gui.enhancements(self.home) == {})          # as the last of the two builds left it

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
