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
class Alone(unittest.TestCase):
    """Programs that have one file of the port in them, in tests/, and are linked with the others"""

    # A stand-in for every recompiled routine that the port has taken the place of, and one for the window, which a test can have its own of
    WINDOW = """#include "kr/kr.h"
#include "kr/kr_overlay.h"
#include <stdlib.h>
#define UNLESS_THE_TEST_HAS_ONE __attribute__((weak))
int kr_overlay_is_player(void) { return 0; }
int kr_overlay_classic_mode(void) { return 0; }
uint8_t kr_overlay_net_features(void) { return 0; }
UNLESS_THE_TEST_HAS_ONE int kr_overlay_is_online(void) { return 0; }
UNLESS_THE_TEST_HAS_ONE unsigned kr_overlay_net_port(void) { return 0; }
UNLESS_THE_TEST_HAS_ONE void kr_overlay_register_view_key(void (*pressed)(void)) { (void)pressed; }
void kr_overlay_register_pointer(int (*is_free)(void), uint16_t (*does)(const kr_pointer *p)) { (void)is_free; (void)does; }
void kr_overlay_register_escape(int (*does)(uint16_t *buttons)) { (void)does; }
void kr_overlay_register_writing(int (*wants)(unsigned port), void (*written)(unsigned port, uint32_t character)) { (void)wants; (void)written; }
"""
    TESTS = {"ground": ("terrain", "gives the block back"), "own_view": ("effects", "for whoever has them in sight")}

    def test_no_header_hides_one_of_the_system(self):
        # The comparisons with the original compile with -I port. There a features.h was taken for glibc's.
        headers = "".join(f"#include <{name}.h>\n" for name in ("ctype", "errno", "fenv", "limits", "math", "signal", "stddef", "stdint", "stdio",
                                                                 "stdlib", "string", "time"))
        for cc in compilers():
            subprocess.run([cc, "-std=c11", "-D_DEFAULT_SOURCE", "-fsyntax-only", "-I", ROOT / "port", "-I", ROOT / "native", "-x", "c", "-"],
                           input=headers, text=True, check=True, timeout=60)

    def test_with_the_rest_of_the_port(self):
        import swd_port
        from port import table
        for cc in compilers():
            with tempfile.TemporaryDirectory() as tmp:
                stand_ins = Path(tmp) / "stand_ins.c"
                stand_ins.write_text(self.WINDOW + "".join(f"void f_{address:08x}(kr_ctx *c) {{ (void)c; abort(); }}\n"
                                                           for address, _ in table.ported(swd_port.GAME)))
                sources = [stand_ins, *sorted((ROOT / "port").glob("*.c")), *(ROOT / f"tests/test_port_{name}.c" for name in self.TESTS),
                           *(RUNTIME / f"kr_{part}.c" for part in
                             ("core", "dev", "bios", "disc", "aica", "voice", "mixer", "maple", "state", "film", "picture")),
                           *(RUNTIME.parent / "lib" / f"kr_{part}.c" for part in ("files", "backup", "mpeg"))]
                subprocess.run([cc, "-std=c11", "-O1", "-ffp-contract=off", "-fno-strict-aliasing", "-Wall", "-Wextra", "-Werror",
                                "-D_DEFAULT_SOURCE", "-I", INCLUDE, "-I", RUNTIME, "-c", *sources], check=True, timeout=600, cwd=tmp)
                objects = {source.stem: Path(tmp) / f"{source.stem}.o" for source in sources}
                for name, (own, last_words) in self.TESTS.items():
                    with self.subTest(cc=cc, test=name):
                        others = [path for stem, path in objects.items() if stem != own and not stem.startswith("test_port_")]
                        exe = Path(tmp) / name
                        subprocess.run([cc, objects[f"test_port_{name}"], *others, "-lm", "-o", exe], check=True, timeout=300)
                        result = subprocess.run([exe], capture_output=True, text=True, timeout=60)
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertIn(last_words, result.stdout)


if __name__ == "__main__":
    unittest.main()
