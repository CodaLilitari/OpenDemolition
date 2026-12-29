"""play/controls.txt: the game's keyboard, mouse and gamepad layout (docs/controls.md)."""

import os
from pathlib import Path
import re
import shutil
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
CONTROLS = ROOT / "play/controls.txt"
TOOL = ROOT / "katana-recomp/tools/bindings.py"
CC = shutil.which(os.environ.get("CC", "clang" if os.name == "nt" else "cc"))

# What docs/controls.md says each thing is bound to.
EXPECTED = {
    "up": "key:W key:Up pad:dpad-up",
    "down": "key:S key:Down pad:dpad-down",
    "left": "key:A key:Left pad:dpad-left",
    "right": "key:D key:Right pad:dpad-right",
    "right-trigger": "mouse:left key:LCtrl key:E pad:right-trigger",
    "left-trigger": "mouse:right key:LShift key:Q pad:left-trigger",
    "b": "mouse:wheel-up mouse:wheel-down mouse:middle key:F key:K pad:east",
    "y": "key:R key:I pad:north",
    "a": "key:Space key:J pad:south",
    "x": "key:U pad:west",
    "start": "key:Enter pad:start",
    "stick-left": "pad:lstick-left",
    "stick-right": "pad:lstick-right",
    "stick-up": "pad:lstick-up",
    "stick-down": "pad:lstick-down",
    "fast": "key:Tab",
    "mouse-steer": "turn",
    "mouse-turn": "30",
    "mouse-bank": "20",
    "mouse-power": "3",
    "mouse-full": "88",
    "pad-vibration": "1",
}


def table(text):
    return {name: " ".join(value.split()) for name, value in
            (line.split("#")[0].split("=", 1) for line in text.splitlines() if "=" in line.split("#")[0])
            for name in [name.strip()]}


class Controls(unittest.TestCase):
    def test_the_file_says_what_the_document_says(self):
        text = CONTROLS.read_text(encoding="ascii")
        got = table(text)
        for name, value in EXPECTED.items():
            self.assertEqual(got.get(name), value, name)
        self.assertAlmostEqual(float(got["mouse-ease"]), 0.1)
        self.assertEqual(set(got) - set(EXPECTED), {"mouse-ease"})
        # Nothing is bound twice, and nothing to one of the window's own keys.
        sources = [s for name, value in got.items() if not name.startswith(("mouse-", "pad-")) for s in value.split()]
        keys_and_mouse = [s for s in sources if not s.startswith("pad:")]
        self.assertEqual(len(keys_and_mouse), len(set(keys_and_mouse)))
        self.assertFalse({"key:Escape", "key:F10", "key:F11", "key:F12"} & set(sources))
        for source in sources:
            self.assertRegex(source, r"^(key|mouse|pad):[A-Za-z0-9-]+$")

    def test_the_document_names_the_same_keys(self):
        page = (ROOT / "docs/controls.md").read_text(encoding="utf-8")
        for phrase in ("W or Up", "S or Down", "Left mouse button, Left Ctrl or E", "Right mouse button, Left Shift or Q",
                       "Mouse wheel, middle button, F or K", "R or I", "Space or J (A), Enter (Start)"):
            self.assertIn(phrase, page)

    @unittest.skipUnless(CC and TOOL.is_file(), "needs a C compiler and the toolkit's bindings checker")
    def test_the_toolkit_reads_it_to_the_same_table(self):
        sys.path.insert(0, str(TOOL.parent))
        import bindings
        status, out, err = bindings.check([CONTROLS], CC)
        self.assertEqual((status, err), (0, ""))
        got = table(out)
        for name, value in EXPECTED.items():
            self.assertEqual(got.get(name), value, name)
        self.assertTrue(re.fullmatch(r"0\.1\d*", got["mouse-ease"]))


if __name__ == "__main__":
    unittest.main()
