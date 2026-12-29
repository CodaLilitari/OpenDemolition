"""The port (port/, docs/port.md) without a disc: its table and map, and its ground on a made-up arena.

What compares it with the game itself is tools/swd_port.py check and runs. They need a disc image.
"""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1] / "tools")]
from test_native_build import INCLUDE, ROOT, compilers  # noqa: E402

RUNTIME = ROOT / "katana-recomp/runtime/src"
KIT = (ROOT / "katana-recomp/tools/port/__init__.py").is_file()


@unittest.skipUnless(KIT, "needs Katana (git submodule update --init)")
class Tables(unittest.TestCase):
    def setUp(self):
        import swd_port
        from port import table
        self.game, self.table = swd_port.GAME, table

    def test_what_table_writes_is_up_to_date(self):
        for path, text in self.table.written(self.game).items():
            self.assertEqual(path.read_text(encoding="utf-8"), text,
                             f"{path.name}: run python3 -B tools/swd_port.py table")

    def test_every_ported_routine_is_on_the_map(self):
        counts, files = self.table.coverage(self.game)
        self.assertEqual(sum(n for n, _ in files.values()), counts["done"][0] + counts["idle_done"][0])
        self.assertEqual(counts["needed"][0] + counts["idle"][0], len(self.table.routines(self.game)))
        # Since 23 December 2026 all of the game's own code is C, but for what native/ replaces.
        self.assertEqual(counts["needed"][0], counts["done"][0] + counts["native"][0])

    def test_the_map_covers_the_games_own_code(self):
        at = self.game.code[0]
        for address, (size, _, _) in sorted(self.table.routines(self.game).items()):
            self.assertGreaterEqual(address, at)
            self.assertGreater(size, 0)
            at = address + size
        self.assertLessEqual(at, self.game.code[1])


@unittest.skipUnless(KIT and compilers() and os.name != "nt", "needs Katana, and a C compiler that is not on Windows")
class Ground(unittest.TestCase):
    def test_on_a_made_up_arena(self):
        import swd_port
        from port import table
        with tempfile.TemporaryDirectory() as tmp:
            stand_ins = Path(tmp) / "stand_ins.c"
            stand_ins.write_text('#include "kr/kr.h"\n#include "kr/kr_overlay.h"\n#include <stdlib.h>\n'
                                 "int kr_overlay_is_player(void) { return 0; }\nint kr_overlay_is_online(void) { return 0; }\n" + "".join(
                f"void f_{address:08x}(kr_ctx *c) {{ (void)c; abort(); }}\n" for address, _ in table.ported(swd_port.GAME)))
            sources = [ROOT / "tests/test_port_ground.c", stand_ins,
                       *(p for p in sorted((ROOT / "port").glob("*.c")) if p.name != "terrain.c"),
                       *(RUNTIME / f"kr_{part}.c" for part in
                         ("core", "dev", "bios", "disc", "aica", "voice", "mixer", "maple", "state", "film", "picture")),
                       *(RUNTIME.parent / "lib" / f"kr_{part}.c" for part in ("files", "backup", "mpeg"))]
            for cc in compilers():
                with self.subTest(cc=cc):
                    exe = Path(tmp) / "ground"
                    subprocess.run([cc, "-std=c11", "-O1", "-ffp-contract=off", "-fno-strict-aliasing", "-Wall", "-Wextra",
                                    "-Werror", "-D_DEFAULT_SOURCE", "-I", INCLUDE, "-I", RUNTIME, *sources, "-lm", "-o", exe],
                                   check=True, timeout=300)
                    result = subprocess.run([exe], capture_output=True, text=True, timeout=60)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("gives the block back", result.stdout)


if __name__ == "__main__":
    unittest.main()
