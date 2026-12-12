# Reproducing startup and the level loop

These tests use the [US V1.001 disc and executable](../data/known-files.json). The game runs entirely from local inputs. Keep the image, extracted files, generated C, executable and logs outside the checkout. The checks report numbers and addresses only.

## Build once

Use Python 3.10 or newer, GCC or Clang, and a recursive checkout. The following examples start in this repository with a separate `../dc-work` directory. Choose a fresh destination outside all Git checkouts.

```sh
python -B tools/swd_disc.py identify ../dc-work/game.chd
python -B tools/swd_disc.py extract ../dc-work/game.chd ../dc-work/boot /1ST_READ.BIN
python -B tools/swd_disc.py tracks ../dc-work/game.chd ../dc-work/tracks --require-cdfl
python -B katana-recomp/tools/headless.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --build-only
```

The strict track export uses [libFLAC](https://github.com/CodaLilitari/katana-recomp/blob/9b578b92250f89414eeca9228110692907d2011f/docs/chd.md) for mixed hunks. On Windows, set `KR_LIBFLAC` to the absolute path of a trusted library or export under Linux. Pre-existing output files block export. In a strict Linux export all three SHA-256 digests matched the previous data tracks. That includes the 148 sectors of track 1 and 147 of track 3 previously filled with zeros. The data tracks and `disc.toc` can be used by either build. CD audio samples are absent.

The last command prints the new executable path. On Windows, add `--cc "C:\Program Files\LLVM\bin\clang.exe"` if LLVM is outside `PATH`. See the [Katana runner guide](https://github.com/CodaLilitari/katana-recomp/blob/9b578b92250f89414eeca9228110692907d2011f/docs/headless.md) for compiler options and diagnostic limits.

## Check the build

Replace the first argument with the trusted local executable just printed. Keep the matching boot file and track directory in the next two positions.

```sh
python -B tools/check_startup.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks
```

The checker verifies the track layout in `disc.toc` and hashes the boot file and all three data tracks before running. Run `python -B -m unittest discover tests` to test the checker itself with synthetic traces and no disc. It clears inherited `KR_*` settings, launches each case in a fresh process, checks that every input change was sampled and verifies branch-specific reads and function entries. It writes one JSON object per successful case and exits nonzero on failure. Use `--case retry`, for example, to isolate one path. The default diagnostic timeout is 60 seconds per case. A separate subprocess deadline allows ten more seconds. Use `--timeout` on slower machines.

## Measured on 12 December 2026

At Katana [9b578b9](https://github.com/CodaLilitari/katana-recomp/commit/9b578b92250f89414eeca9228110692907d2011f), Windows Clang 20 and Linux GCC 15 agreed on the following observations with the same input hashes. The trace stops at the first device event at or after the requested cycle number. These are historical measurements. The checker asserts behavior so that changing a timing estimate need not invalidate every observation.

| Case | Requested cycles | Stop cycle | YUV textures | TA blocks | Render requests | DMA reads |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `logos` | 6,000,000,000 | 6,000,000,028 | 841 | 74,383 | 1,733 | 682 |
| `retry` | 2,600,000,000 | 2,600,006,092 | 18 | 4,395 | 69 | 29 |
| `shell` | 10,500,000,000 | 10,500,005,312 | 18 | 6,324,534 | 2,698 | 155 |
| `select` | 10,500,000,000 | 10,500,005,316 | 18 | 10,329,038 | 2,688 | 239 |
| `desert` | 15,500,000,000 | 15,500,004,802 | 18 | 10,343,936 | 3,003 | 425 |
| `frames` | 15,500,000,000 | 15,500,004,829 | 18 | 26,124,269 | 3,797 | 425 |
| `pause` | 15,500,000,000 | 15,500,004,819 | 18 | 26,163,734 | 3,796 | 425 |
| `resume` | 15,500,000,000 | 15,500,004,802 | 18 | 26,133,290 | 3,795 | 425 |

- **Logos.** With neutral input, DMA covered all sectors of `LUCAS.SFD`, `ACTIVISION.SFD` and `LUXOFLUX.SFD`. The run polled `0x8C0D0CE6` 3,366 times. An extended diagnostic run also read `INTRO.SFD`. The first two textures used to be the limit. See [the sound-heap and clock diagnosis](https://github.com/CodaLilitari/katana-recomp/blob/9b578b92250f89414eeca9228110692907d2011f/docs/aica.md).
- **Retry.** Press Start on frames 90–95, then 300–305, and A on 480–485. The first press skips startup movies. The second leaves the title loop at `0x8C061640`. The game scans eight memory-unit slots and opens a prompt via `0x8C05FEC0` from `PR=0x8C06AC5E`, with `R5=0x5000001B`. A repeats the scan. The run visited 16 slots and opened the prompt twice.
- **Shell.** Add Left on frames 420–425 before confirming. This time the game performs one eight-slot scan, enters `0x8C06A340` and reads all 2,010 sectors of `/SHELL/SHELL.EXP`. In the previous build a missing jump-table bound stopped the run at `0x8C0BA272` with target `0x8C0BA320`. The taken edge of `bt/s` at `0x8C0BA252` must carry the write at `0x8C0BA254`. The recovered table at `0x8C0BA28C` contains six signed word offsets.
- **Select.** After the same Left and A sequence, press A for ten frames every 375 frames from 1,000 through 2,875. A local diagnostic probe saw `0x8C061C80` receive screen IDs 0, 1 and 2 in R5 and handlers `0x8C069020`, `0x8C068820`, `0x8C0668A0` in R6. The checked trace visited all three handlers and read all 15 sectors of `/SELECT1/WVSH001.STA` at FAD 384294. Without the additional A presses only the first handler ran.

### Selection stream

The first read used request ID 2714. In the earlier build, a subcode poll replaced that handle and the stream stalled after one sector. With [one outstanding command](https://github.com/CodaLilitari/katana-recomp/blob/9b578b92250f89414eeca9228110692907d2011f/docs/gdrom.md), the guest can collect its DMA result. The log records 12 busy responses to command 34 during the longer tests.

A separate wait followed six sectors. The guest opened channel 12 with a 4,096-byte format 3 buffer and requested events at sample positions 4,096 and 8,192. With [marker callbacks](https://github.com/CodaLilitari/katana-recomp/blob/9b578b92250f89414eeca9228110692907d2011f/docs/aica.md), the trace records 16 requests at `0x8C0D2098` and 15 visits each to `0x8C0D35A4`, `0x8C0D7B60` and `0x8C0D7330`. The first call to the stream handler was at cycle 9,681,092,139. This measures buffer servicing only.

### The post-load input gate

The four longest cases read all 1,165 sectors of `/LEVELS/DESERT.EXP` starting at FAD 540414 and all 17 of `/GAME.FNT` at FAD 531565. All stop at virtual frame 4,650. Between the first two the only input difference is a ten-frame A press starting at frame 3,850.

| Evidence | `desert` | `frames` |
| --- | ---: | ---: |
| Input service at `0x8C0543E0` | 1,461 | 667 |
| Flag setter at `0x8C05BD20`, return address `0x8C05107E` | 0 | 1 |
| Frame routine at `0x8C04EE40`, return address `0x8C051096` | 0 | 796 |
| Object list pass at `0x8C078900` | 0 | 796 |
| Pair test at `0x8C075E40` | 0 | 156,573 |

Without the fresh press, the last input service call returns to `0x8C050EFC` and the trace remains at the gate testing mask `0x00040000` near `0x8C05101E`. With it, the first frame call occurs at cycle 12,856,410,262. A previous build stopped shortly afterward at the unresolved relative branch `0x8C0A618C` targeting `0x8C0A61C0`. The updated scanner follows the guarded table. The loop visits the list rooted at `0x8C20C160` and calls the pair routine from `0x8C07895C`. Its distance comparisons support the [inferred names](../symbols/swd_us_v1.001.csv). Counts measure tests performed, not the number of collisions.

### Pause and resume

The routine near `0x8C0541A4` puts new button edges in the high 16 bits of the input state. The frame path at `0x8C04F182` tests mask `0x00080000`. The handler at `0x8C052A00` references pause and resume strings near `0x8C05354E` and `0x8C0538A4`. The checker distinguishes entry, remaining in the handler and exit through the return addresses in the trace.

| Case | Additional Start frames | Frame routine | Pause handler | Object list pass | Pair tests |
| --- | --- | ---: | ---: | ---: | ---: |
| `frames` | none | 796 | 0 | 796 | 156,573 |
| `pause` | 4,320–4,329 | 795 | 325 | 470 | 91,239 |
| `resume` | 4,320–4,329 and 4,550–4,559 | 794 | 231 | 567 | 111,167 |

Each pause entered `0x8C0C0F00` and `0x8C05BB40` once with return addresses `0x8C052AFA` and `0x8C052B00`. In `pause` the last object pass preceded the first menu call. In `resume` the trace passed through `0x8C05BBE0` and `0x8C0C0F60` in that order with returns to `0x8C053AEC` and `0x8C053AF2`. The object pass then ran again. This checks the response to two separate presses while the frame loop continues.

### Graphics checks

The checker now rejects orphan vertices, invalid list types, interrupted parameters, reserved commands and nonfinite polygon positions. It reports short strips and any pending half parameter separately. Add `--queues` to include a summary of store-queue writes. See the [address survey and operand RAM correction](graphics.md) for what changed since the first six-case run.

The [file manifest](../data/disc-files-us-v1.001.tsv) lists LBAs. Add 150 for the drive's FAD. The tests distinguish guest progress from output. They do not verify visible text or graphics, audible playback, save data, or a playable match.
