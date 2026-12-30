"""Run the mouse in the menus (port/pointer.c) without a window, a game build or disc data."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
INCLUDE = ROOT / "katana-recomp/runtime/include"
CC = shutil.which(os.environ.get("CC", "clang" if os.name == "nt" else "cc"))
if not CC and os.name == "nt" and not os.environ.get("CC"):
    CC = shutil.which(str(Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "LLVM/bin/clang.exe"))


@unittest.skipUnless(CC and (INCLUDE / "kr/kr_overlay.h").is_file(), "needs a C compiler and Katana's headers")
class Pointer(unittest.TestCase):
    def test_what_it_presses(self):
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder) / ("pointer.exe" if os.name == "nt" else "pointer")
            subprocess.run([CC, "-std=c11", "-O1", "-DKR_STANDALONE", "-D_CRT_SECURE_NO_WARNINGS", "-Wall", "-Wextra", "-Werror", "-UNDEBUG",
                            "-I", INCLUDE, ROOT / "tests/test_pointer.c", "-o", exe], check=True, timeout=120)
            result = subprocess.run([exe], capture_output=True, text=True, timeout=120)
            self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
