#!/usr/bin/env python3
"""Inspect a Star Wars: Demolition Dreamcast disc image (CHD or GDI). Read-only.

A thin wrapper around katana-recomp's tools/dcdisc.py that checks `identify`
against this project's data/known-files.json by default.

    python tools/swd_disc.py identify  game.chd
    python tools/swd_disc.py ls        game.chd
    python tools/swd_disc.py extract   game.chd out_dir [/1ST_READ.BIN ...]
    python tools/swd_disc.py hashes    game.chd
    python tools/swd_disc.py tracks    game.chd new_out_dir --require-cdfl

For CHD cdfl hunks, configure libFLAC as described in katana-recomp/docs/chd.md.

Clone with --recursive, or run `git submodule update --init`, so that katana-recomp/ is there.
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TOOLKIT = os.path.join(ROOT, "katana-recomp", "tools")

if not os.path.isfile(os.path.join(TOOLKIT, "dcdisc.py")):
    sys.exit("katana-recomp/ is missing: run `git submodule update --init` first.")

sys.path.insert(0, TOOLKIT)

import dcdisc  # noqa: E402

if __name__ == "__main__":
    sys.exit(dcdisc.main(default_known=os.path.join(ROOT, "data", "known-files.json")))
