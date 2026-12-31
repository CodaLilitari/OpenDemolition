"""tools/screenshots.py, docs/screenshots and the README agree on what the pictures are."""

from pathlib import Path
import re
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import arena_checks  # noqa: E402
import check_startup  # noqa: E402
import screenshots  # noqa: E402

FOLDER = ROOT / "docs/screenshots"
# Pictures there that tools/screenshots.py does not make; each has a row and a paragraph in its README.
ELSEWHERE = {"online-windows",       # the host's window in the Windows online check (docs/online.md)
             "online-own-views"}     # the windows of four players, put together


class Screenshots(unittest.TestCase):
    def test_every_picture_is_made_by_the_tool_and_described(self):
        names = {name for name, _, _, _ in screenshots.SHOTS + screenshots.WIDE}
        self.assertEqual({p.stem for p in FOLDER.glob("*.jpg")}, names | ELSEWHERE)
        self.assertEqual(set(p.suffix for p in FOLDER.iterdir()), {".jpg", ".md", ".png"})
        setup = {"setup.png", "setup-build.png", "setup-player.png"}
        online = {"online-main.png", "online-menu.png", "online-host.png", "online-join.png", "online-match.png",
                  "online-players.png", "online-waiting.png", "online-open.png"}
        start = {"start.png", "start-enhancements.png", "start-controls.png"}
        self.assertEqual({p.name for p in FOLDER.glob("*.png")}, setup | online | start)
        for doc in (FOLDER / "README.md", ROOT / "docs/online.md"):
            text = doc.read_text(encoding="utf-8")
            for name in online:
                self.assertIn(name + ")", text)
        for doc in (FOLDER / "README.md", ROOT / "docs/play.md"):
            text = doc.read_text(encoding="utf-8")
            for name in setup | start:
                self.assertIn(name + ")", text)
        self.assertIn("docs/screenshots/start.png", (ROOT / "README.md").read_text(encoding="utf-8"))

        notes = (FOLDER / "README.md").read_text(encoding="utf-8")
        for name in ELSEWHERE:
            self.assertIn(f"| [{name}.jpg]({name}.jpg) | ", notes, name)
        for name, case, request, _ in screenshots.SHOTS + screenshots.WIDE:
            row = re.search(rf"^\| \[{re.escape(name)}\.jpg\]\({re.escape(name)}\.jpg\) \| [^|]+ \| `([\w-]+)` \| ([\d,]+) \|$",
                            notes, re.M)
            self.assertIsNotNone(row, name)
            self.assertEqual((row[1], int(row[2].replace(",", ""))), (case, request), name)
            self.assertIn(case, (*arena_checks.ARENAS, "two-players", "four-players"))

    def test_the_readme_shows_each_picture(self):
        readme = (ROOT / "README.md").read_text(encoding="utf-8")
        for name, _, _, _ in screenshots.SHOTS:
            self.assertIn(f"](docs/screenshots/{name}.jpg)](docs/screenshots/{name}.jpg)", readme)
        guide = (ROOT / "docs/play.md").read_text(encoding="utf-8")
        for name, _, _, _ in screenshots.WIDE:
            self.assertIn(f"](screenshots/{name}.jpg)](screenshots/{name}.jpg)", guide)

    def test_a_script_is_the_case_then_driving(self):
        for case in arena_checks.ARENAS:
            script = screenshots.script(case)
            base = dict(arena_checks.arena_scripts(check_startup.LEVEL))[case]
            self.assertTrue(script.startswith(base + ","), case)
            frames = [int(change.split(":")[0]) for change in script.split(",")]
            self.assertEqual(frames, sorted(frames), case)
        driving = screenshots.driving()
        self.assertEqual(driving[0], "4000:0010:80800000")              # Up from frame 4000
        self.assertIn("4100:0010:808000ff", driving)                    # the laser's first pulse
        self.assertIn("4200:0010:ff800000", driving)                    # the swing right, between pulses
        self.assertIn("4420:0010:008000ff", driving)                    # the swing left, firing
        self.assertEqual(driving[-1], "4700:0000:80800000")             # and everything let go
        self.assertLess(max(int(c.split(":")[0]) for c in driving), screenshots.FRAMES + 1)

    def test_the_two_player_script(self):
        script = screenshots.script("two-players")
        changes = script.split(",")
        self.assertEqual(changes[0], "B5:0000")                         # a second controller from the start
        self.assertIn("1000:0020", changes)                             # Down to 2 PLAYER GAMES
        self.assertIn("B2700:0004", changes)                            # player two picks a contestant
        for port in ("", "B"):                                          # frames rise for each port
            frames = [int(c.split(":")[0].lstrip("B")) for c in changes if c.startswith("B") == (port == "B")]
            self.assertEqual(frames, sorted(set(frames)), port or "A")
        for change in changes:
            self.assertRegex(change, r"^B?\d+:[0-9a-f]{4}(:[0-9a-f]{8})?$")


if __name__ == "__main__":
    unittest.main()
