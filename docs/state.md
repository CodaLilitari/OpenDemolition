# Save states

The standalone build saves at [named C checkpoints](native.md#saves-and-online-play). It uses a separate version tag and stores the resolved picture in disk saves only. The historical checks below were made with earlier builds.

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

## The play build

Katana [1a4166a](https://github.com/CodaLilitari/katana-recomp/commit/1a4166a) gave the play build F5 (save the machine in `states/quick.state`) and F9 (load it back), and the options `--load-state FILE`, `--save-state N:FILE` and `KR_STATE_HASHES` ([Katana's play guide](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#save-states)). A snapshot of this game in the play build is 29,492,104 bytes: the renderer's recorded lists add about 2 MB.

Checked with the drive into the Desert that [`tools/dump_textures.py`](../tools/dump_textures.py) uses (the `frames` script and its tour, `SWD_INSTANT_FILES=1`, `SWD_FRESH_INPUT=1`), every native table, scale 1, `--unthrottled --mute`, to frame 4700 (3,879 render requests):

- **Linux** (GCC 13.3, Mesa's llvmpipe 25.2 under Xvfb). The run wrote its state at safe point 4300. A new process loaded it at its first safe point and drew the frames of render requests 3700, 3800 and 3879 byte for byte as the Katana 5d883b4 build that ran the whole way without states; all 400 safe points from 4300 had the same fingerprints. The same was checked on the `steer` script (the intro crawl, as the play build does not follow a script that waits for functions): 200 safe points and three frames.
- **Windows** (the twelfth build, MinGW, NVIDIA RTX 5070 Ti, driver 621.47), on Andrei's PC with `check-states.bat`: the same three runs. A load of its own state drew the three frames byte for byte as the run that wrote it, with the same fingerprints at all 400 safe points.

## Linux and Windows

The two builds' fingerprints, frame by frame, from power-on:

| | Safe points | Cycle count | HOST fingerprint | GAME fingerprint |
| --- | --- | --- | --- | --- |
| Linux and Windows, each from power-on | 1 to 4699 | the same at every one | the same at every one | the same up to 3061, different from 3062 |
| Windows from Linux's state at 4300, and Linux | 4300 to 4699 | the same | the same | the same at every one |
| Windows from its own state at 4300, and Windows | 4300 to 4699 | the same | the same | the same at every one |

`tools/state_diff.py` on the two states at 4300 found one part different: video RAM, 23,066 of 8,388,608 bytes, in 4,651 runs from `0xA527FE0E` to `0xA56CEDDA`, each word a step of one in one colour channel. Everything else, including main RAM, sound RAM, the context and every device, was the same byte for byte. Those must be frames the game read back: the play build writes the GPU's pixels into video RAM only when the game reads a frame it drew (`0x8C057EC0` copies the frame on display for its transitions, [library-boundary.md](library-boundary.md)), and llvmpipe and NVIDIA round a few pixels differently. Safe point 3062 is the first frame after one such read whose pixels differ. **So the game itself runs the same on both hosts, frame for frame; only the pixels of a frame read back from a GPU differ.** From Linux's state, Windows went on with Linux's fingerprints, and drew the same three frames as from its own: the arena does not show the frame read back.

### With the frames read back drawn on the CPU

Katana [034502a](https://github.com/CodaLilitari/katana-recomp/commit/034502a) draws a frame the game reads back again with the CPU preview's reference renderer, instead of taking the GPU's picture. In the drive above the game read back two frames (at its transitions), and each was drawn again from the same lists as the GPU had drawn it. The thirteenth build (`kr_play-readback.exe`, `check-readback.bat`, on Andrei's PC) and the same Katana on Linux, the same drive to frame 4700:

| | Safe points | Lines that differ |
| --- | --- | --- |
| Linux and Windows, each from power-on | 1 to 4699 | none: cycle count and both fingerprints the same at every one |
| Windows from Linux's state at 4300, and Linux | 4300 to 4699 | none |

The two states written at safe point 4300, one by each host, were the same file, byte for byte (29,511,131 bytes). Windows from Linux's state drew render requests 3700, 3800 and 3879 byte for byte as Windows from power-on did. **The same build runs this game the same on both hosts, frame for frame, picture of the transitions included.**

## Rewinding

Rollback ([online.md](online.md#rollback)) needs a checkpoint every frame, and Katana [b092b7e](https://github.com/CodaLilitari/katana-recomp/commit/b092b7e) makes one cheap: it copies only the 4 KB pages of main, video and sound memory that were written since the last, and the small parts ([Katana's state.md](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/state.md#rewinding)). On this game, while driving in the Desert, a frame writes about 650 KB of main RAM (at most 800 KB), 5 KB of sound memory and no video memory; the renderer's recorded lists (2.2 MB) are most of the rest. (Since Katana 20133f5 those are kept by reference and not copied, and a checkpoint takes a third of the time it took.)

**Checked on 15 December 2026** with a headless trace build of that Katana and every native table, on all 21 reference cases, each run twice: plainly with `KR_STATE_HASHES`, and with `KR_STATE_REWIND=10:4 KR_STATE_VERIFY_PAGES=1`, which takes a checkpoint at every safe point, goes back 4 at every tenth reached for the first time, and compares every page not marked as written at every checkpoint.

| Cases | Safe points | Rewinds | Safe points gone through again | Different when gone through again | Pages written and not marked | Fingerprints against the plain run |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| all 21, from `logos` to `steer` | 86,430 | 8,643 | 34,572 | 0 | 0 | the same at every safe point |

So every place that writes this game's memory marks it, the movies' included, and going back and on again changes nothing. The play build with the same marks drove into the Desert with the same fingerprints as the build before them at all 4,699 frames.

## What this does not show yet

- **Other hosts and compilers**: macOS, ARM, a Clang build of the play program.
- **The game's own reading of the clock.** The runs agree because the runtime's time is virtual; whether that holds over a whole match with four players is not checked.
- **Memory units** are left as they are by a load, as a real one would be.
