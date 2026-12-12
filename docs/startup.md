# Reproducing the headless front end

These tests use the [US V1.001 disc and executable](../data/known-files.json). The game runs entirely from local inputs. Keep the image, extracted files, generated C, executable and logs outside the checkout. The checks report numbers and addresses only.

## Build once

Use Python 3.10 or newer, GCC or Clang, and a recursive checkout. The following examples start in this repository with a separate `../dc-work` directory. Choose a fresh destination outside all Git checkouts.

```sh
python -B tools/swd_disc.py identify ../dc-work/game.chd
python -B tools/swd_disc.py extract ../dc-work/game.chd ../dc-work/boot /1ST_READ.BIN
python -B tools/swd_disc.py tracks ../dc-work/game.chd ../dc-work/tracks
python -B katana-recomp/tools/headless.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --build-only
```

The last command prints the new executable path. On Windows, add `--cc "C:\Program Files\LLVM\bin\clang.exe"` if LLVM is outside `PATH`. See the [Katana runner guide](https://github.com/CodaLilitari/katana-recomp/blob/002c9ca5da2036f0ab76b26b20ea328624e092c8/docs/headless.md) for compiler options and diagnostic limits.

## Check the build

Replace the first argument with the trusted local executable just printed. Keep the matching boot file and track directory in the next two positions.

```sh
python -B tools/check_startup.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks
```

The checker hashes the boot file and all three data tracks before running. It clears inherited `KR_*` settings, launches each case in a fresh process, checks that every input change was sampled and verifies branch-specific reads and function entries. It writes one JSON object per successful case and exits nonzero on failure. Use `--case retry`, for example, to isolate one path. The default diagnostic timeout is 60 seconds per case. A separate subprocess deadline allows ten more seconds. Use `--timeout` on slower machines.

## Measured on 12 December 2026

At Katana [002c9ca](https://github.com/CodaLilitari/katana-recomp/commit/002c9ca5da2036f0ab76b26b20ea328624e092c8), Windows Clang 20 and Linux GCC 15 agreed on the following observations with the same input hashes. The trace stops at the first device event at or after the requested cycle number. These are historical measurements. The checker asserts behavior so that changing a timing estimate need not invalidate every observation.

| Case | Requested cycles | Stop cycle | YUV textures | TA blocks | Render requests | DMA reads |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `logos` | 6,000,000,000 | 6,000,000,028 | 841 | 74,383 | 1,733 | 682 |
| `retry` | 2,600,000,000 | 2,600,006,092 | 18 | 4,395 | 69 | 29 |
| `shell` | 10,500,000,000 | 10,500,005,344 | 18 | 5,735,862 | 2,698 | 155 |
| `select` | 10,500,000,000 | 10,500,005,303 | 18 | 9,425,058 | 2,612 | 157 |

- **Logos.** With neutral input, DMA covered all sectors of `LUCAS.SFD`, `ACTIVISION.SFD` and `LUXOFLUX.SFD`. The run polled `0x8C0D0CE6` 3,366 times. An extended diagnostic run also read `INTRO.SFD`. The first two textures used to be the limit. See [the sound-heap and clock diagnosis](https://github.com/CodaLilitari/katana-recomp/blob/002c9ca5da2036f0ab76b26b20ea328624e092c8/docs/aica.md).
- **Retry.** Press Start on frames 90–95, then 300–305, and A on 480–485. The first press skips startup movies. The second leaves the title loop at `0x8C061640`. The game scans eight memory-unit slots and opens a prompt via `0x8C05FEC0` from `PR=0x8C06AC5E`, with `R5=0x5000001B`. A repeats the scan. The run visited 16 slots and opened the prompt twice.
- **Shell.** Add Left on frames 420–425 before confirming. This time the game performs one eight-slot scan, enters `0x8C06A340` and reads all 2,010 sectors of `/SHELL/SHELL.EXP`. In the previous build a missing jump-table bound stopped the run at `0x8C0BA272` with target `0x8C0BA320`. The taken edge of `bt/s` at `0x8C0BA252` must carry the write at `0x8C0BA254`. The recovered table at `0x8C0BA28C` contains six signed word offsets.
- **Select.** After the same Left and A sequence, press A for ten frames every 375 frames from 1,000 through 2,875. A local diagnostic probe saw `0x8C061C80` receive screen IDs 0, 1 and 2 in R5 and handlers `0x8C069020`, `0x8C068820`, `0x8C0668A0` in R6. The checked trace visited all three handlers and requested the first sector of `/SELECT1/WVSH001.STA` at FAD 384294. Without the additional A presses only the first handler ran.

The [file manifest](../data/disc-files-us-v1.001.tsv) lists LBAs. Add 150 for the drive's FAD. The tests distinguish guest progress from output. They do not verify visible text or graphics, audible playback, save data, or a playable match.
