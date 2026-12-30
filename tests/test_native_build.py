"""Compile our own code for the game the way the player is built: optimised, warnings as errors.

v0.3.0 could not be built with GCC 10 or later on Linux. GCC warned about text that might be
cut in native/swd_online.c, a warning it only gives at -O2, and the menu tests compile without
optimisation. No SDL, game build or disc is needed here.
"""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
INCLUDE = ROOT / "katana-recomp/runtime/include"
TRANSLATE = ROOT / "katana-recomp/runtime/translate"
# katana-recomp/tools/play.py's flags for a game's own files.
FLAGS = ["-std=c11", "-O2", "-ffp-contract=off", "-fno-strict-aliasing", "-Wall", "-Wextra", "-Werror",
         "-D_CRT_SECURE_NO_WARNINGS" if os.name == "nt" else "-D_DEFAULT_SOURCE"]


def compilers():
    """Every GCC and Clang to be found, each once."""
    names = [os.environ.get("CC"), "cc", "gcc", "clang", *(f"gcc-{n}" for n in range(9, 20)),
             *(f"clang-{n}" for n in range(14, 25))]
    if os.name == "nt":
        names.append(str(Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "LLVM/bin/clang.exe"))
    found = {}
    for name in filter(None, names):
        path = shutil.which(name)
        if path:
            found.setdefault(Path(path).resolve(), path)
    return list(found.values())


@unittest.skipUnless((INCLUDE / "kr/kr.h").is_file() and compilers(), "needs a C compiler and Katana's headers")
class NativeBuild(unittest.TestCase):
    def test_every_native_file_compiles_without_a_warning(self):
        sources = [(path, []) for path in sorted((ROOT / "native").glob("*.c")) + sorted((ROOT / "port").glob("*.c"))
                   if path.name != "swd_recompiled.c"]
        self.assertLessEqual({"swd_online.c", "terrain.c"}, {path.name for path, _ in sources})
        sources += [(ROOT / "native" / name, ["-DKR_TRANSLATES", "-I", TRANSLATE]) for name in ("swd_online.c", "swd_pad.c", "swd_recompiled.c")]
        with tempfile.TemporaryDirectory() as tmp:
            for cc in compilers():
                for source, more in sources:
                    with self.subTest(cc=cc, file=source.name, more=more[:1]):
                        result = subprocess.run([cc, *FLAGS, *more, "-I", INCLUDE, "-c", source, "-o", "out.o"], cwd=tmp,
                                                capture_output=True, text=True, timeout=120)
                        self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
