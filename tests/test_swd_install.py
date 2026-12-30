"""Disc-free installation tests using small substitutes for Katana's two tools."""

import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import swd_install as setup  # noqa: E402


NATIVE = Path(__file__).resolve().parents[1] / "native"
NATIVE_FILES = ("online-us-v1.001.csv", "swd_online.c", "pad-us-v1.001.csv", "swd_pad.c", "port-us-v1.001.csv")
PORT_FILES = ("ground.c", "sky.c")


# Test images contain only the synthetic boot bytes. The tools are separate
# processes so arguments, working directories and log output are exercised.
EXTRACT = """
from pathlib import Path
import sys
action, source, target, entry = sys.argv[1:]
assert action == 'extract' and entry == '/1ST_READ.BIN'
assert Path(target).parent == Path.cwd() and Path(source).is_absolute()
Path(target).mkdir()
data = Path(source).read_bytes()
if data == b'unreadable':
    sys.exit('test disc read error')
(Path(target) / '1ST_READ.BIN').write_bytes(data)
print('read boot file')
"""

PLAY = """
from pathlib import Path
import sys
args = sys.argv
def value(flag):
    return args[args.index(flag) + 1]
assert Path(args[1]).read_bytes() == b'expected boot'
assert Path(value('--scratch')) == Path.cwd()
assert Path(value('--cc')).is_absolute()
assert value('--name') == 'OpenDemolition'
native = Path(__file__).resolve().parents[2] / 'native'
given = {f: [Path(args[i + 1]) for i, a in enumerate(args) if a == f] for f in ('--overrides', '--native')}
names, port = ('online', 'pad'), sorted((native.parent / 'port').glob('*.c'))
assert given['--overrides'] == [native / f'{name}-us-v1.001.csv' for name in names + ('port',) * bool(port)]
assert given['--native'] == [native / f'swd_{name}.c' for name in names] + port
assert all(path.is_file() for paths in given.values() for path in paths)
assert '--scale' not in args and '--fullscreen' not in args
assert args.count('--allow-warnings') == 1
if '--sdl' in args:
    assert Path(value('--sdl')).is_dir()
"""

MAKE_PLAYER = """
out = Path('kr-headless-test')
out.mkdir()
player = out / ('kr_play.exe' if sys.platform == 'win32' else 'kr_play')
player.write_bytes(b'local player')
player.chmod(0o755)
if sys.platform == 'win32':
    (out / 'SDL3.dll').write_bytes(b'local SDL')
print('Built:', player.absolute())
"""


PLAY += MAKE_PLAYER


class Install(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name).resolve()
        self.root = self.base / "source files"
        self.tools = self.root / "katana-recomp/tools"
        self.folder = self.base / "local player"
        self.image = self.base / "disc image.CHD"
        self.image.write_bytes(b"expected boot")
        self.sdk = self.base / "SDL3 SDK"
        for name in ("include/SDL3/SDL.h", "lib/x64/SDL3.lib", "lib/x64/SDL3.dll"):
            path = self.sdk / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
        for path in (self.tools, self.root / "data", self.root / "play", self.root / "native", self.root / "port"):
            path.mkdir(parents=True)
        shutil.copyfile(NATIVE / "player.csv", self.root / "native/player.csv")
        for name in NATIVE_FILES:
            (self.root / "native" / name).touch()
        for name in (*PORT_FILES, "swd_port.h"):
            (self.root / "port" / name).touch()
        (self.root / "play/controls.txt").write_text("standard controls", encoding="utf-8")
        boot = {"sha256": hashlib.sha256(self.image.read_bytes()).hexdigest()}
        (self.root / "data/known-files.json").write_text(
            json.dumps({"builds": [{"boot_file": boot}]}), encoding="utf-8")
        (self.tools / "dcdisc.py").write_text(EXTRACT, encoding="utf-8")
        self.play = self.tools / "play.py"
        self.play.write_text(PLAY, encoding="utf-8")
        self.phases = []
        patch = mock.patch.object(setup, "ROOT", self.root)
        patch.start()
        self.addCleanup(patch.stop)

    def install(self):
        return setup.install(self.image, self.folder, self.sdk, sys.executable, self.phases.append)

    def native_tree(self):
        (self.root / "tools").mkdir()
        for name in ("native/program-us-v1.001.csv", "native/swd_program.c", "tools/swd_build.py",
                     "katana-recomp/tools/standalone.py"):
            (self.root / name).touch()
        (self.tools / "dcdisc.py").write_text("""
from pathlib import Path
import sys
action, source, flag, known = sys.argv[1:]
assert action == "identify" and flag == "--known"
assert Path(known).is_file()
sys.exit(0 if Path(source).read_bytes() == b'expected boot' else 1)
""", encoding="utf-8")
        self.play.write_text("""
from pathlib import Path
import sys
args = sys.argv
assert args.count("--standalone") == 1 and "--waits" not in args
assert args[args.index("-j") + 1] == "1"
assert not any(a.lower().endswith((".bin", ".chd", ".gdi")) for a in args)
assert not (Path.cwd() / "boot").exists()
for f in ("program-us-v1.001.csv", "swd_program.c", "port-us-v1.001.csv", "ground.c", "sky.c"):
    assert len([a for a in args if Path(a).name == f]) == 1
""" + MAKE_PLAYER, encoding="utf-8")

    def test_native_installer_only_validates_disc(self):
        self.native_tree()
        self.install()
        self.assertTrue(setup.is_installed(self.folder))
        self.assertEqual(self.image.read_bytes(), b"expected boot")
        self.assertEqual(self.phases[0], "Checking the US V1.001 disc image")

    def recompiled_tree(self):
        """A source that also has what makes the player with the game's own program"""
        self.native_tree()
        (self.root / "native/swd_recompiled.c").touch()
        (self.tools / "translate.py").touch()
        known = json.loads((self.root / "data/known-files.json").read_text(encoding="utf-8"))
        known["builds"][0]["boot_file"]["size"] = 13
        (self.root / "data/known-files.json").write_text(json.dumps(known), encoding="utf-8")
        self.play.write_text("""
import sys
if "--translate" in sys.argv:
    args = sys.argv[1:]
    assert "--standalone" not in args and args[args.index("--boot-bytes") + 1] == "13" and len(args[args.index("--boot-sha256") + 1]) == 64
    native = [Path(args[i + 1]).name for i, a in enumerate(args) if a == "--native"]
    assert native == ["swd_online.c", "swd_pad.c", "swd_recompiled.c"]
    assert not any("port-us" in a or a.lower().endswith((".bin", ".chd", ".gdi")) for a in args)
    assert Path.cwd().name == "OpenDemolition-recompiled"
""".replace("import sys\n", "from pathlib import Path\nimport sys\n", 1).replace("    assert Path.cwd", """
    out = Path("kr-headless-other")
    out.mkdir()
    player = out / ("kr_play.exe" if sys.platform == "win32" else "kr_play")
    player.write_bytes(b"recompiled player")
    player.chmod(0o755)
    if sys.platform == "win32":
        (out / "SDL3.dll").write_bytes(b"local SDL")
    assert Path.cwd""") + "    sys.exit()\n" + self.play.read_text(encoding="utf-8"), encoding="utf-8")

    def test_recompiled_player_is_built_when_it_is_wanted(self):
        self.recompiled_tree()
        other = setup.recompiled_path(self.folder)
        self.install()
        self.assertFalse(other.exists())
        native = setup.player_path(self.folder)
        native.write_bytes(b"kept")
        both = lambda: setup.install(self.image, self.folder, self.sdk, sys.executable, self.phases.append, both=True)
        self.assertEqual(both(), native)
        self.assertEqual((native.read_bytes(), other.read_bytes()), (b"kept", b"recompiled player"))
        self.assertIn("Building the recompiled version.", self.phases)
        self.play.write_text("raise SystemExit('unexpected rebuild')", encoding="utf-8")
        both()
        self.assertFalse(list(self.folder.glob("swd-*")))

    def test_both_players_at_once(self):
        self.recompiled_tree()
        setup.install(self.image, self.folder, self.sdk, sys.executable, both=True)
        self.assertEqual(setup.player_path(self.folder).read_bytes(), b"local player")
        self.assertEqual(setup.recompiled_path(self.folder).read_bytes(), b"recompiled player")
        self.assertTrue(setup.is_installed(self.folder))

    def test_a_source_without_the_recompiled_player_says_so(self):
        self.recompiled_tree()
        (self.root / "native/swd_recompiled.c").unlink()
        with self.assertRaisesRegex(setup.InstallError, "swd_recompiled.c"):
            setup.install(self.image, self.folder, self.sdk, sys.executable, both=True)
        self.assertFalse(setup.player_path(self.folder).exists())       # both or none, so that it can be tried again
        self.install()

    def test_mismatched_disc_cannot_start_native_build(self):
        self.native_tree()
        self.image.write_bytes(b"wrong game")
        with self.assertRaisesRegex(setup.InstallError, "US V1.001"):
            self.install()
        self.assertFalse(setup.player_path(self.folder).exists())

    def test_native_tree_never_falls_back_when_incomplete(self):
        self.native_tree()
        for name in ("native/program-us-v1.001.csv", "native/swd_program.c", "tools/swd_build.py",
                     "katana-recomp/tools/standalone.py", "native/port-us-v1.001.csv"):
            file = self.root / name
            file.unlink()
            with self.subTest(name=name), self.assertRaises(setup.InstallError):
                setup._native(self.root)
            file.touch()

    def test_version_follows_player_when_launcher_changes(self):
        version = self.root / "VERSION.txt"
        version.write_text("v0.2.0", encoding="ascii")
        self.install()
        version.write_text("v0.3.0", encoding="ascii")
        self.install()
        marker = self.folder / setup.VERSION
        self.assertEqual(marker.read_text(encoding="ascii").strip(), "v0.2.0")

    def test_first_launch(self):
        self.assertFalse(setup.is_installed(self.folder))
        player = self.install()
        self.assertEqual(player, setup.player_path(self.folder))
        self.assertEqual(player.read_bytes(), b"local player")
        self.assertTrue(setup.is_installed(self.folder))
        self.assertEqual((self.folder / "disc.txt").read_text(encoding="utf-8").strip(), str(self.image))
        self.assertEqual((self.folder / "controls.txt").read_text(), "standard controls")
        self.assertEqual((self.folder / "options.txt").read_text().splitlines(),
                         ["--bindings controls.txt", "--memory saves", "--states states"])
        self.assertTrue((self.folder / "saves").is_dir())
        self.assertTrue((self.folder / "states").is_dir())
        self.assertIn("Built:", (self.folder / "setup.log").read_text(encoding="utf-8"))
        self.assertGreaterEqual(len(self.phases), 4)
        self.assertFalse(list(self.folder.glob("swd-*")))
        self.assertFalse(list(self.folder.rglob("1ST_READ.BIN")))
        self.assertEqual(self.image.read_bytes(), b"expected boot")
        if os.name == "nt":
            self.assertEqual((self.folder / "SDL3.dll").read_bytes(), b"local SDL")

    def test_reuse_with_moved_gdi_preserves_user_files(self):
        player = self.install()
        (self.root / "native/swd_online.c").unlink()
        files = ("saves/A1.bin", "states/quick.state", "controls.txt", "options.txt")
        for name in files:
            (self.folder / name).write_bytes(b"keep me")
        self.play.write_text("raise SystemExit('unexpected rebuild')", encoding="utf-8")
        self.assertEqual(self.install(), player)
        self.image = self.image.rename(self.base / "moved.gdi")
        self.assertFalse(setup.is_installed(self.folder))
        self.assertEqual(self.install(), player)
        self.assertTrue(setup.is_installed(self.folder))
        self.assertEqual((self.folder / "disc.txt").read_text(encoding="utf-8").strip(), str(self.image))
        for name in files:
            self.assertEqual((self.folder / name).read_bytes(), b"keep me")

    def test_verified_source_supplies_tools_online_code_boot_hash_and_controls(self):
        source = shutil.copytree(self.root, self.base / "verified update")
        (source / "play/controls.txt").write_text("updated controls", encoding="utf-8")
        (self.root / "native/online-us-v1.001.csv").unlink()
        (self.tools / "dcdisc.py").write_text("raise SystemExit(1)", encoding="utf-8")
        self.play.write_text("raise SystemExit(1)", encoding="utf-8")
        (self.root / "data/known-files.json").write_text("{}", encoding="utf-8")
        player = setup.install(self.image, self.folder, self.sdk, sys.executable, source=source)
        self.assertEqual(player.read_bytes(), b"local player")
        self.assertEqual((self.folder / "controls.txt").read_text(), "updated controls")
        self.assertEqual(setup.ROOT, self.root)

    def test_missing_native_sources_stop_fresh_build(self):
        for name in ("player.csv", *NATIVE_FILES):
            with self.subTest(name=name), mock.patch.object(setup, "_toolchain") as toolchain:
                path = self.root / "native" / name
                kept = path.read_bytes()
                path.unlink()
                with self.assertRaisesRegex(setup.InstallError, name):
                    self.install()
                toolchain.assert_not_called()
                self.assertFalse(setup.player_path(self.folder).exists())
                self.assertFalse((self.folder / setup.VERSION).exists())
                path.write_bytes(kept)

    def test_a_port_is_whole_or_not_there(self):
        table, folder = self.root / "native/port-us-v1.001.csv", self.root / "port"
        for name in PORT_FILES:
            (folder / name).unlink()
        with self.assertRaisesRegex(setup.InstallError, "files of port/"):
            self.install()
        table.unlink()                      # as in a release from before v0.5.0
        self.assertEqual(self.install().read_bytes(), b"local player")

    def test_native_list_must_name_files_beside_it(self):
        listing = self.root / "native/player.csv"
        (self.root / "outside.c").touch()
        for text in ("", "table,code\n", "table\nonline-us-v1.001.csv\n", "table,code\nonline-us-v1.001.csv,\n",
                     "table,code\nonline-us-v1.001.csv,../outside.c\n", "table,code\nonline-us-v1.001.csv,swd_gone.c\n"):
            with self.subTest(text=text):
                listing.write_text(text, encoding="ascii")
                with self.assertRaises(setup.InstallError):
                    self.install()
                self.assertFalse(setup.player_path(self.folder).exists())

    def test_frame_clock_belongs_to_the_source_being_built(self):
        self.assertNotIn("--waits", setup._native(self.root))
        (self.root / "port/console_picture.c").touch()
        with self.assertRaisesRegex(setup.InstallError, "waits-us-v1.001"):
            setup._native(self.root)
        waits = self.root / "native/waits-us-v1.001.txt"
        waits.write_text("8c0c4e7a\n", encoding="ascii")
        self.assertEqual(setup._native(self.root)[-6:],
                         ["--waits", waits, "--define", "KR_FRAME_CLOCK", "--define", "KR_PATIENCE=KR_CPU_HZ"])

    def test_release_being_built_decides_its_native_code(self):
        source = shutil.copytree(self.root, self.base / "newer release")
        for name in ("later-us-v1.001.csv", "swd_later.c"):
            (source / "native" / name).touch()
        with (source / "native/player.csv").open("a", encoding="ascii") as listing:
            listing.write("later-us-v1.001.csv,swd_later.c\n")
        play = source / "katana-recomp/tools/play.py"
        play.write_text(PLAY.replace("('online', 'pad')", "('online', 'pad', 'later')"), encoding="utf-8")
        player = setup.install(self.image, self.folder, self.sdk, sys.executable, source=source)
        self.assertEqual(player.read_bytes(), b"local player")

    def test_update_keeps_both_source_trees_free_of_generated_files(self):
        source = shutil.copytree(self.root, self.base / "verified update")
        for parent in (self.root, source):
            with self.subTest(parent=parent):
                target = parent / "nested" / "player"
                with self.assertRaisesRegex(setup.InstallError, "outside"):
                    setup.install(self.image, target, self.sdk, sys.executable, source=source)
                self.assertFalse(target.parent.exists())

    def test_wrong_boot_never_reaches_compiler(self):
        self.image.write_bytes(b"different region")
        with mock.patch.object(setup, "_build") as build:
            with self.assertRaisesRegex(setup.InstallError, "US V1.001"):
                self.install()
            build.assert_not_called()
        self.assertFalse(setup.is_installed(self.folder))
        self.assertFalse(list(self.folder.glob("swd-*")))

    def test_failed_change_keeps_previous_player_and_disc(self):
        player = self.install()
        self.image = self.base / "bad.gdi"
        self.image.write_bytes(b"unreadable")
        with self.assertRaisesRegex(setup.InstallError, "setup.log"):
            self.install()
        self.assertIn("test disc read error", (self.folder / "setup.log").read_text())
        self.assertTrue(setup.is_installed(self.folder))
        self.assertEqual(player.read_bytes(), b"local player")

    def test_failed_compilation_discards_partial_output_and_allows_retry(self):
        self.play.write_text(PLAY + "\nraise SystemExit(3)\n", encoding="utf-8")
        with self.assertRaisesRegex(setup.InstallError, "Build failed"):
            self.install()
        self.assertFalse(setup.player_path(self.folder).exists())
        self.assertFalse(list(self.folder.glob("swd-*")))
        self.play.write_text(PLAY, encoding="utf-8")
        self.assertEqual(self.install().read_bytes(), b"local player")

    def test_missing_output_does_not_count_as_success(self):
        self.play.write_text("print('Built: nowhere')", encoding="utf-8")
        with self.assertRaisesRegex(setup.InstallError, "did not produce"):
            self.install()
        self.assertFalse(setup.is_installed(self.folder))

    def test_rejects_unrelated_folder(self):
        self.folder.mkdir()
        log = self.folder / "setup.log"
        log.write_text("unrelated", encoding="utf-8")
        with self.assertRaisesRegex(setup.InstallError, "empty folder"):
            self.install()
        self.assertEqual(list(self.folder.iterdir()), [log])
        self.assertEqual(log.read_text(), "unrelated")

    def test_repository_and_source_paths_are_rejected_before_writing(self):
        repo = self.base / "worktree"
        repo.mkdir()
        (repo / ".git").touch()
        for parent in (self.root, repo):
            with self.subTest(parent=parent):
                self.folder = parent / "nested" / "player"
                with self.assertRaisesRegex(setup.InstallError, "outside"):
                    self.install()
                self.assertFalse(self.folder.parent.exists())

    def test_invalid_input_and_missing_toolkit(self):
        self.image = self.image.rename(self.base / "not an image.bin")
        with self.assertRaisesRegex(setup.InstallError, "chd"):
            self.install()
        self.image = self.image.rename(self.base / "game.chd")
        self.play.unlink()
        with self.assertRaisesRegex(setup.InstallError, "Katana"):
            self.install()
        self.assertFalse(self.folder.exists())

    def test_missing_dependencies(self):
        with self.assertRaisesRegex(setup.InstallError, "SDL3"):
            setup.install(self.image, self.folder, self.base / "missing", sys.executable)
        with self.assertRaisesRegex(setup.InstallError, "GCC or Clang"):
            setup.install(self.image, self.folder, self.sdk, str(self.base / "no-compiler"))
        with mock.patch.object(setup.shutil, "which", return_value=None):
            with self.assertRaisesRegex(setup.InstallError, "pkg-config"):
                setup.install(self.image, self.folder)

    def test_windows_sdk_selection(self):
        prefix = self.base / "mingw" / "x86_64-w64-mingw32"
        for name in ("include/SDL3/SDL.h", "bin/SDL3.dll"):
            file = prefix / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.touch()
        with mock.patch.object(setup, "WINDOWS", True), mock.patch.dict(os.environ, {"CC": ""}), \
                mock.patch.object(setup.shutil, "which", side_effect=lambda tool: tool):
            self.assertEqual(setup._toolchain(self.sdk, None)[0].name, "clang")
            self.assertEqual(setup._toolchain(prefix.parent, None)[0].name, "gcc")
            with self.assertRaisesRegex(setup.InstallError, "MinGW"):
                setup._toolchain(self.sdk, "gcc")

    def test_pythonw_starts_hidden_console_interpreter(self):
        console = self.base / "python.exe"
        console.touch()
        with (mock.patch.object(setup, "WINDOWS", True),
              mock.patch.object(sys, "executable", str(self.base / "pythonw.exe")),
              mock.patch.object(subprocess, "CREATE_NO_WINDOW", 0x08000000, create=True),
              mock.patch.object(subprocess, "run") as run,
              (self.base / "test.log").open("wb") as log):
            run.return_value.returncode = 0
            setup._run(["play.py"], self.base, log, 5, "Build failed.")
            self.assertEqual(run.call_args.args[0], [console, "-B", "play.py"])
            self.assertEqual(run.call_args.kwargs["creationflags"], 0x08000000)
            self.assertIs(run.call_args.kwargs["stdout"], log)

    def test_linux_pkg_config_and_default_cc(self):
        with (mock.patch.object(setup, "WINDOWS", False),
              mock.patch.dict(os.environ, {"CC": ""}),
              mock.patch.object(setup.shutil, "which", side_effect=lambda tool: tool) as which):
            compiler, sdk = setup._toolchain(None, None)
            self.assertEqual(compiler.name, "cc")
            self.assertIsNone(sdk)
            which.assert_any_call("pkg-config")

    def test_timeout_cleanly_reports_the_log(self):
        with mock.patch.object(setup.subprocess, "run", side_effect=subprocess.TimeoutExpired("extract", 180)):
            with self.assertRaisesRegex(setup.InstallError, "timed out.*setup.log"):
                self.install()
        self.assertFalse(list(self.folder.glob("swd-*")))


if __name__ == "__main__":
    unittest.main()
