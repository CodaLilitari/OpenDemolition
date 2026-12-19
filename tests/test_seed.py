"""Run the native seed hook without a disc or a game build."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CC = shutil.which(os.environ.get("CC", "clang" if os.name == "nt" else "cc"))
INCLUDE = ROOT / "katana-recomp/runtime/include"

# The hook writes one word through Katana's inline RAM accessors.
PROBE = r"""
#include "kr/kr.h"
#include <stdio.h>
#include <stdlib.h>

void swd_seed(kr_ctx *c);
static uint8_t ram[16 * 1024 * 1024];
uint8_t *kr_ram = ram;
uint8_t kr_ram_pages[4096];
void kr_write32_slow(kr_ctx *c, uint32_t a, uint32_t v) { abort(); }

int main(void) {
    kr_ctx c = {0};
    c.r[4] = 0x1234;
    swd_seed(&c);
    uint32_t seed;
    memcpy(&seed, ram + 0x0EBD20, sizeof seed);
    printf("%08x", (unsigned)seed);
    return 0;
}
"""


@unittest.skipUnless(CC and (INCLUDE / "kr/kr.h").is_file(), "needs a C compiler and Katana's headers")
class Seed(unittest.TestCase):
    def test_only_one_to_eight_hex_digits_override_the_game(self):
        with tempfile.TemporaryDirectory() as tmp:
            probe = Path(tmp) / "probe.c"
            probe.write_text(PROBE, encoding="ascii")
            exe = Path(tmp) / ("probe.exe" if os.name == "nt" else "probe")
            subprocess.run([CC, "-std=c11", "-D_CRT_SECURE_NO_WARNINGS", "-I", INCLUDE,
                            ROOT / "native/swd_seed.c", probe, "-o", exe], cwd=tmp, check=True, timeout=60)
            env = os.environ.copy()
            env.pop("SWD_SEED", None)
            for text, want in ((None, "00001234"), ("", "00001234"), ("0", "00000000"),
                               ("0000523a", "0000523a"), ("0Xff", "000000ff"), ("ffffffff", "ffffffff"),
                               ("100000000", None), ("000000001", None), ("0x", None), ("-1", None),
                               (" 1", None), ("+1", None), ("1g", None)):
                with self.subTest(seed=text):
                    if text is not None:
                        env["SWD_SEED"] = text
                    result = subprocess.run([exe], env=env, capture_output=True, text=True, timeout=5)
                    self.assertEqual(result.returncode, 0 if want else 2, result.stderr)
                    self.assertEqual(result.stdout, want or "")
