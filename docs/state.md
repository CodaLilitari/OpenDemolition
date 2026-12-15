# Save states

Online play starts here. Both kinds of netcode Andrei asked for need the whole machine as a value: lockstep play compares it between the players every frame, and rollback goes back to it and plays the frames again. Katana's runtime takes it at a **safe point** after each vertical blank, where nothing of the recompiled code is on the host's stack ([Katana's state.md](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/state.md) has how and why). This page is what that does with Demolition.

## Checked on 15 December 2026

Linux, GCC 13.3, Katana [322468c](https://github.com/CodaLilitari/katana-recomp/commit/322468c), a trace build with every native table (files, seed, pad, saves), the US V1.001 executable and tracks that [check_startup.py](../tools/check_startup.py) verifies, and the reference cases' following scripts and seed:

```sh
python3 -B katana-recomp/tools/headless.py PATH/1ST_READ.BIN --scratch ../builds --build-only \
    --overrides native/files-us-v1.001.csv --overrides native/seed-us-v1.001.csv \
    --overrides native/pad-us-v1.001.csv --overrides native/backup-us-v1.001.csv \
    --native native/swd_files.c --native native/swd_seed.c --native native/swd_pad.c --native native/swd_backup.c
```

- **A safe point every frame changes nothing.** The `desert` case to its cycle target, once as it is and once with `KR_STATE_HASHES` (4,585 safe points, each one an unwinding of the host's stack and a fingerprint of the machine): the two trace logs were the same, byte for byte, 722 lines, including every watched function's first and last cycle and the last 256 function entries.
- **Going back comes back the same.** `KR_STATE_TEST=N:M` saves at safe point N, runs to M, loads, runs to M again and compares both fingerprints at every safe point. In the menus (`desert`, 1500 to 1700), in the arena with nobody steering (`desert`, 4100 to 4400) and while the script steers (`steer`, 4050 to 4300): the same at every safe point.
- **In another process too.** `steer` saved its state at safe point 4100 (cycle 13,666,391,707; 27,318,626 bytes) with `KR_STATE_SAVE`. A new process with `KR_STATE_LOAD` loaded it at its first safe point and went on: all 551 safe points from 4100 to 4650 had the same cycle and the same two fingerprints as the run that saved it, the run stopped at the same cycle (15,500,004,815) with the same `PR` and `SR`, and its last 256 function entries were the same. The controller script went on from where the snapshot left it.

Fingerprints cost time: two a frame took the `desert` run from 11.4 s to 42.6 s. They are for checks; a snapshot alone is a 27 MB copy.

## What this does not show yet

- **The play build has no quick save or load yet.** Its renderer keeps the tile-accelerator lists the game is part-way through sending, and those have to go into a snapshot too.
- **Another host.** These fingerprints agree run after run on one machine. The same build on Windows has not been compared, and online play needs exactly that.
- **The frames this game reads back.** `0x8C057EC0` copies the frame on display for its transitions ([library-boundary.md](library-boundary.md)); in the play build that frame comes from the GPU, so it differs between GPUs, and after a load it is the last frame drawn before it.
- **Memory units** are left as they are by a load, as a real one would be.
