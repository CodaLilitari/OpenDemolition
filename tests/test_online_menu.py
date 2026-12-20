"""Run the standalone Online menu controls without SDL, a game build or network access."""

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
class OnlineMenu(unittest.TestCase):
    def build_and_run(self, name):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / ("menu.exe" if os.name == "nt" else "menu")
            subprocess.run([CC, "-std=c11", "-D_CRT_SECURE_NO_WARNINGS", "-Wall", "-Wextra", "-Werror",
                            "-I", INCLUDE, "-I", ROOT / "native", ROOT / "tests" / name, "-o", exe],
                           cwd=tmp, check=True, timeout=60)
            subprocess.run([exe], cwd=tmp, check=True, timeout=5)

            if name == "test_online_hook.c":
                subprocess.run([exe, "agent"], cwd=tmp, check=True, timeout=5)

    def test_controls_and_launch_requests(self):
        self.build_and_run("test_online_menu.c")

    def test_retail_navigation_and_offline_gates(self):
        self.build_and_run("test_online_hook.c")
