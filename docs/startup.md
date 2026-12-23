# Reproducing OpenDemolition startup and the level loop

**Here to play?** Follow [one-time setup](play.md#one-time-setup). The launcher handles extraction and compilation. This page covers the separate developer tests.

These tests use the [US V1.001 disc and executable](../data/known-files.json). The game runs entirely from local inputs. Keep the image, extracted files, generated C, executable and logs outside the checkout. The checks report numbers and addresses only.

## Build once

Use Python 3.10 or newer, GCC or Clang, and a [recursive checkout](../README.md#bring-your-own-disc). The following examples start in this repository with a separate `../dc-work` directory. Choose a fresh destination outside all Git checkouts.

```sh
python -B tools/swd_disc.py identify ../dc-work/game.chd
python -B tools/swd_disc.py extract ../dc-work/game.chd ../dc-work/boot /1ST_READ.BIN
python -B tools/swd_disc.py tracks ../dc-work/game.chd ../dc-work/tracks --require-cdfl
python -B katana-recomp/tools/headless.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --build-only --discard-intermediates
```

The strict track export uses [libFLAC](https://github.com/CodaLilitari/katana-recomp/blob/8418b1f520312ddedc538f9d417731355b8f7229/docs/chd.md) for mixed hunks. On Windows, set `KR_LIBFLAC` to the absolute path of a trusted library or export under Linux. Pre-existing output files block export. In a strict Linux export all three SHA-256 digests matched the previous data tracks. That includes the 148 sectors of track 1 and 147 of track 3 previously filled with zeros. The data tracks and `disc.toc` can be used by either build. CD audio samples are absent.

The last command prints the new executable path. It needs temporary room for translation and compilation, then keeps only the runner. Omit `--discard-intermediates` if you want to inspect the generated C and object files. Existing builds are left alone. On Windows, add `--cc "C:\Program Files\LLVM\bin\clang.exe"` if LLVM is outside `PATH`. See the [Katana runner guide](https://github.com/CodaLilitari/katana-recomp/blob/fa04d7c2d934e4add3d21c8699b96b1d156c2491/docs/headless.md#build-and-run-options) for compiler options and diagnostic limits.

## Check the build

Replace the first argument with the trusted local executable just printed. Keep the matching boot file and track directory in the next two positions.

```sh
python -B tools/check_startup.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks
```

The checker verifies the track layout in `disc.toc` and hashes the boot file and all three data tracks before running. Run `python -B -m unittest discover tests` to test the checker itself with synthetic traces and no disc. It clears inherited `KR_*` settings, launches each case in a fresh process, checks that every input change was sampled and verifies branch-specific reads and function entries. It writes one JSON object per successful case and exits nonzero on failure. Use `--case retry`, for example, to isolate one path.

Each run must have one cycle stop and one set of device and graphics
summaries. The [trace checks](../tests/test_startup.py) reject duplicate
or malformed counters, watches extending past the stop, and a single hit
with inconsistent return addresses. The stop frame must agree with
Katana's integer clock of 3,333,333 cycles per virtual frame. Queue
tracing requires one complete summary with zero untracked sites.

| Option | Coverage |
| --- | --- |
| No options or `--suite startup` | Nine cases from the logos through Desert pause and resume |
| [`--suite arenas`](arenas.md) | All eight arenas, including the base `frames` case |
| [`--suite motion`](motion.md) | Three matched Desert runs, including `frames` |
| `--suite all` | All 21 distinct cases, including three selection variants |
| `--queues` | Include a store-queue summary with any of the above |
| `--texture-probes` | Check [three points per texture reference](graphics.md#three-reads-per-submitted-reference) and report aggregate counters |

The [cross-platform results](arenas.md#cross-platform-retest) used [Katana 053383d](https://github.com/CodaLilitari/katana-recomp/commit/053383d1996b8b2882cc6fcf7f93b7f1c9f26555) and a fresh trace build. For level cases the checks also verify the [ten EXP layouts](containers.md), the filename and bundle arguments, object counts, the order of screen entries and a post-load input poll. A single motion case reports sample measurements. Run the full motion suite to compare inputs. The default diagnostic timeout is 60 seconds per case. A separate subprocess deadline allows ten more seconds. Use `--timeout` on slower machines.

## Inspect a selected render request

[The frame checker](preview.md) uses the same verified inputs and case definitions. You can save an individual local PNG, compare the eight arenas, or generate an offline viewer for all 21 cases. Its additional checks do not change the reference format below.

## Compare a full report

The normal checker tests behavior. For an exact comparison, capture the
full output in a new file outside the checkout. Run the second command
only if the first succeeds.

```sh
python -B tools/check_startup.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --suite all --queues --texture-probes > ../dc-work/run.jsonl
python -B tools/compare_runs.py ../dc-work/run.jsonl
```

Expect `All 21 cases match the US V1.001 reference.` The [reference](../data/summary-sha256-us-v1.001.json)
holds one SHA-256 digest per case. Windows Clang 20.1.8 and Linux GCC
15.2.0 produced identical reports from fresh builds on 12 December 2026
using [Katana a2f1f70](https://github.com/CodaLilitari/katana-recomp/commit/a2f1f70e0099fb19de088fbb867307feedd3a8cc)
and [this checker](https://github.com/CodaLilitari/OpenDemolition/blob/0458d4c8c3687b6fa6748ad2b5e612f36ad03c93/tools/check_startup.py).
The [comparison tool](../tools/compare_runs.py) hashes each complete JSON
object, including the case name, using the ASCII bytes of Python's
`json.dumps(row, sort_keys=True, separators=(",", ":"), allow_nan=False)`.
Case order, line endings and JSON spacing do not matter.

To locate a difference between two local builds, keep the first report,
save the second as `other.jsonl` and run the following command.

```sh
python -B tools/compare_runs.py ../dc-work/run.jsonl --against ../dc-work/other.jsonl
```

This compares the two reports directly and names the changed top-level
fields. A one-cycle change in the first case prints `logos differs in cycles`.
Exit code 0 means the summaries agree, 1 indicates a difference and 2
indicates an input error such as a duplicate or missing case. The tool
accepts UTF-8 and Windows PowerShell's UTF-16 output with a byte order mark.

Keep the reports local. A changed timing estimate can alter a digest even
when every behavior check passes. Investigate the named cases before
updating any reference. Matching summaries only cover the recorded
measurements. They cannot verify the image, sound or every intermediate
value.

## Scripts that follow the game

The cases press buttons on fixed frames: Start on frame 300, confirm on 2,875. That suits one timing only. A build that loads faster, or runs a library natively, meets the same screens on other frames.

`--follow` runs every case with a script that waits instead ([Katana's `@address`](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/maple.md#waiting-for-the-game)). Each press is counted from the frame the game first enters one of seven functions, by as many frames as it came after that on the baseline:

| Function | What it marks | Frame on the baseline |
| --- | --- | ---: |
| `0x8C061640` | The title screen | 105 |
| `0x8C05FEC0` | The memory-unit prompt | 405 |
| `0x8C069020` | The shell's first screen | 804 |
| `0x8C068820` | Its second, the arena | 1,873 |
| `0x8C0668A0` | Its third, the vehicle | 2,348 |
| `0x8C06BF00` | The first object pass of a loaded level | 3,461 to 3,592 by arena |
| `0x8C05BD20` | The gate into the level loop | 3,853 to 3,859 |

So `2875:0004` becomes `@8c0668a0,…,527:0004`. The first Start, on frame 90, stays where it is: it only has to land while a logo is playing. A release stays in the same part as its press.

[`data/script-waits-us-v1.001.json`](../data/script-waits-us-v1.001.json) holds the frames for each case, and `--record-waits` prints that file again from a baseline runner. The check reads the log's `reached script wait` lines and requires every press on the frame its part's start and its count give.

**On the baseline `--follow` is the same run.** With a runner built from Katana a384ae2, `--suite all --follow --queues --texture-probes` matches all 21 references.

**The random seed.** The game seeds its C library's random numbers once, on frame 2, from the console's timer, so a build that starts up in a different time draws different numbers; that is why the selection voice line used to change. The same data file records the baseline's seed (`0000523a`), and `--follow` passes it as `SWD_SEED`. A build with [`native/swd_seed.c`](../native/swd_seed.c) starts from it and prints the seed it used, which the check then requires; the baseline has no such function and ignores it.

For a repeatable run, set `SWD_SEED` to one through eight hexadecimal digits, optionally prefixed with `0x` or `0X`. For example, `0000523a` and `0x523a` give the same seed. An unset or empty value keeps the timer seed. The [native hook](../native/swd_seed.c) rejects a sign, whitespace, a bare prefix or more than eight digits with exit status 2. The [seed tests](../tests/test_seed.py) include the Windows overflow case.

With both, [the build on the native file library](files.md#on-its-own) passes all 21 cases.

**What a following run takes from the game.** The game draws a random number every frame in the shell, so on another timing it draws another of a vehicle's four selection voice lines, and other vehicles for the arena. `--follow` accepts whichever one line of the right vehicle was read (in full, and no other), and takes the mask of `COMMON.EXP` bundles from the game's own call, held to the same number of bundles. The car's position is read through the car's own object, and a following run requires that object only to stay in one place, not to be where the baseline has it; the frames the input is held over are taken from the run. Everything else is checked as before. On the baseline all of these come out as the fixed-frame checks require, and the full report still matches the references.

The other tools (`check_preview.py`, `check_response.py`, `check_play.py`) still use the fixed frames and are for the baseline. The play build cannot run a script that waits: it has no function-entry hook.

## The references changed on 14 December 2026

[Katana ca86a98](https://github.com/CodaLilitari/katana-recomp/commit/ca86a98) lets the game see its effects play: request `0xAD`, which starts every effect, now moves the position the game reads back and delivers the event it asks for ten samples before the end. Before that the game never retired an effect ([sound.md](sound.md#what-the-driver-reading-settled) has what that did). The game can see this change, so the recorded runs moved with it:

- **Summaries:** 20 of the 21 digests changed; `logos`, which plays no effects, did not. In every changed case the sound interrupt and its ring consumer are entered more often (35 times against 15 in `select`, 139 in `cloudcity`), the stop cycle moves by up to 21 cycles and collision pair tests by a few. The voice stream's own callbacks and requests are unchanged (15 and 16; 18 and 19 in `right2450`), and the checker still requires exactly those.
- **Two runs draw more frames in the same time:** `cloudcity` makes 768 frame calls and 3,793 render requests where it made 759 and 3,784, and `right2450` 793 and 3,785 where it made 792 and 3,784.
- **Frames:** the final image of 19 cases is the same picture, byte for byte. `cloudcity` and `right2450` end on a later request, so their pinned images are new. [preview.md](preview.md#the-final-frames-after-14-december) lists them.
- **The response reference** was measured again; its 16 digests include capture cycles, which moved.

Two complete runs of all 21 cases on Linux with GCC 13.3 gave identical reports before the new digests were recorded, and `check_preview.py --suite all` and `check_response.py` pass against the new files. **No other compiler or platform has run them yet**, so the cross-platform claims below describe the earlier references until Coda's Windows run is in.

## The references changed on 23 December 2026

Katana's system bus now says that it is the one of the console's last chip ([why](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/maple.md#the-fourth-controller)). The game reads that, looks for a fourth controller, and Kamui sets up its rendering a little differently. So every recorded run moved, most by a few cycles:

- **Summaries:** all 21 digests are new. The stop cycles moved by 0 to 179, in `logos` by 954. What else differs is how often the position of a stream is read (`0x8C0D0CE6`, 70 times instead of 68 in all but `logos`) and how many store-queue blocks go to each window. The checks of what the game does pass as before.
- **One run draws more frames in the same time:** `cloudcity` makes 774 frame calls and 3,799 render requests where it made 768 and 3,793.
- **Frames:** the final image of the 20 others is the same picture, byte for byte ([preview.md](preview.md#the-final-frames-after-23-december)).
- **The response reference** was measured again, and its 16 digests are new.
- **Saves** are the same unit, byte for byte (`tools/check_saves.py`).

Two complete runs of all 21 cases on Linux with GCC 13.3 gave identical reports before the new digests were recorded. A runner from before the change still matches the old references. **No other compiler or platform has run the new ones yet.**

## Fresh clone results

On 12 December 2026 we built [OpenDemolition 5694326](https://github.com/CodaLilitari/OpenDemolition/commit/56943262f413b9c44da4086ae96661cc9a2c7c2a)
with [Katana fba99a7](https://github.com/CodaLilitari/katana-recomp/commit/fba99a7c20e0dc6f27e843910bc6b25d930e0557)
from public recursive clones. Each build ran the full checker with
`--suite all --queues --texture-probes`. The last column counts cases
whose complete summaries matched the [reference](../data/summary-sha256-us-v1.001.json).

| Clone source | Build environment | Compiler | Matching cases |
| --- | --- | --- | ---: |
| [GitHub](https://github.com/CodaLilitari/OpenDemolition) | Windows | Clang 20.1.8 | 21/21 |
| [GitLab](https://gitlab.com/codalilitari/opendemolition) | Ubuntu 26.04 in WSL | GCC 15.2.0 | 21/21 |
| GitLab | Ubuntu 26.04 in WSL | Clang 21.1.8 | 21/21 |

All 16 generated C files and `funcs.h` matched across builds after
normalizing line endings to LF. A fresh Linux extraction from the same
CHD, with `--require-cdfl` for track export, reproduced the SHA-256
hashes of the boot file and all three data tracks. The parsed table of
contents matched too. Rerunning the Desert `frames` case from that
export reproduced its reference summary.

## Measured on 12 December 2026

At Katana [8418b1f](https://github.com/CodaLilitari/katana-recomp/commit/8418b1f520312ddedc538f9d417731355b8f7229), Windows Clang 20 and Linux GCC 15 agreed on the following observations with the same input hashes. The trace stops at the first device event at or after the requested cycle number. These are historical measurements. The checker asserts behavior so that changing a timing estimate need not invalidate every observation.

| Case | Requested cycles | Stop cycle | YUV textures | TA blocks | Render requests | DMA reads |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `logos` | 6,000,000,000 | 6,000,000,028 | 841 | 74,383 | 1,733 | 682 |
| `retry` | 2,600,000,000 | 2,600,006,091 | 18 | 4,395 | 69 | 29 |
| `shell` | 10,500,000,000 | 10,500,005,331 | 18 | 6,316,800 | 2,693 | 155 |
| `select` | 10,500,000,000 | 10,500,005,327 | 18 | 9,807,398 | 2,683 | 242 |
| `select1` | 10,500,000,000 | 10,500,005,341 | 18 | 10,099,538 | 2,683 | 213 |
| `desert` | 15,500,000,000 | 15,500,004,803 | 18 | 9,821,928 | 2,994 | 400 |
| `frames` | 15,500,000,000 | 15,500,004,815 | 18 | 25,573,968 | 3,785 | 400 |
| `pause` | 15,500,000,000 | 15,500,004,814 | 18 | 25,418,351 | 3,784 | 400 |
| `resume` | 15,500,000,000 | 15,500,004,834 | 18 | 25,396,822 | 3,783 | 400 |

- **Logos.** With neutral input, DMA covered all sectors of `LUCAS.SFD`, `ACTIVISION.SFD` and `LUXOFLUX.SFD`. The run polled `0x8C0D0CE6` 3,366 times. An extended diagnostic run also read `INTRO.SFD`. The first two textures used to be the limit. See [the sound-heap and clock diagnosis](https://github.com/CodaLilitari/katana-recomp/blob/8418b1f520312ddedc538f9d417731355b8f7229/docs/aica.md).
- **Retry.** Press Start on frames 90–95, then 300–305, and A on 480–485. The first press skips startup movies. The second leaves the title loop at `0x8C061640`. The game scans eight memory-unit slots and opens a prompt via `0x8C05FEC0` from `PR=0x8C06AC5E`, with `R5=0x5000001B`. A repeats the scan. The run visited 16 slots and opened the prompt twice.
- **Shell.** Add Left on frames 420–425 before confirming. This time the game performs one eight-slot scan, enters `0x8C06A340` and reads all 2,010 sectors of `/SHELL/SHELL.EXP`. In the previous build a missing jump-table bound stopped the run at `0x8C0BA272` with target `0x8C0BA320`. The taken edge of `bt/s` at `0x8C0BA252` must carry the write at `0x8C0BA254`. The recovered table at `0x8C0BA28C` contains six signed word offsets.
- **Select.** After the same Left and A sequence, press A for ten frames every 375 frames from 1,000 through 2,875. A local diagnostic probe saw `0x8C061C80` receive screen IDs 0, 1 and 2 in R5 and handlers `0x8C069020`, `0x8C068820`, `0x8C0668A0` in R6. Both selection cases visit all three. Without the additional A presses only the first handler ran.
- **Select1.** Move the last A press from frames 2,875–2,884 to 2,905–2,914. The two scripts read different streams. These names describe file paths. Linking a button timing to an on-screen character requires visual confirmation.

### CD audio and selection

At Katana [9b578b9](https://github.com/CodaLilitari/katana-recomp/commit/9b578b92250f89414eeca9228110692907d2011f) the drive always returned 1. The `frames` log included 32 unimplemented play calls, four for track 12, twenty for 4 and eight for 5. The check at `0x8C0C114E`–`0x8C0C1156` allows 1 and 2 through. The restart path calls through `0x8C0299EC` at `0x8C0C11E0` and sets a counter to 120 at `0x8C0C11EC`. The command 20 wrapper at `0x8C03507E` passes a first track, last track and repeat count to the drive.

With [track timing](https://github.com/CodaLilitari/katana-recomp/blob/8418b1f520312ddedc538f9d417731355b8f7229/docs/gdrom.md), `frames` visits that wrapper four times. Track 12 starts twice, each time followed by a pause. Track 4 starts in the shell and pauses before the level. Track 5 starts after the game font read. In `pause` and `resume` the drive pauses track 5 and only `resume` restarts its clock. The checks verify this sequence, each track's duration in sectors and zero repeats. They need no audio samples; when the track files are there, a render [mixes them](sound.md#the-music).

The changed drive behavior also affects timing. The earlier `select` script read SELECT1. The current build gives the following results with `KR_LOG_GDROM=1`. The checker requires complete sector coverage of the expected stream and rejects reads overlapping the other two tested streams.

| Case | Stream | First FAD | Sectors | First request ID | Busy replies to 34 | First `0x8C0D35A4` cycle |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| `select` | `/SELECT4/WVSH004.STA` | 384898 | 14 | 2710 | 11 | 9,667,760,423 |
| `select1` | `/SELECT1/WVSH001.STA` | 384294 | 15 | 2740 | 12 | 9,767,760,632 |

A subcode poll used to replace the first read handle, leaving the stream stalled after one sector. Keeping one outstanding command lets the guest collect the DMA result.

A separate wait followed six sectors. The guest opened channel 12 with a 4,096-byte format 3 buffer and requested events at sample positions 4,096 and 8,192. With [marker callbacks](https://github.com/CodaLilitari/katana-recomp/blob/8418b1f520312ddedc538f9d417731355b8f7229/docs/aica.md), the trace records 16 requests at `0x8C0D2098` and 15 visits each to `0x8C0D35A4`, `0x8C0D7B60` and `0x8C0D7330`. This measures buffer servicing only. Since [14 December](#the-references-changed-on-14-december-2026) effects report their ends through the first two of those as well, and the stream takes whichever channel is free instead of always 12.

### The post-load input gate

The four longest default cases read all 1,165 sectors of `/LEVELS/DESERT.EXP` starting at FAD 540414 and all 17 of `/GAME.FNT` at FAD 531565. All stop at virtual frame 4,650. Between the first two the only input difference is a ten-frame A press starting at frame 3,850.

| Evidence | `desert` | `frames` |
| --- | ---: | ---: |
| Input service at `0x8C0543E0` | 1,495 | 704 |
| Flag setter at `0x8C05BD20`, return address `0x8C05107E` | 0 | 1 |
| Frame routine at `0x8C04EE40`, return address `0x8C051096` | 0 | 793 |
| Object list pass at `0x8C078900` | 0 | 793 |
| Pair test at `0x8C075E40` | 0 | 140,248 |

Without the fresh press, the last input service call returns to `0x8C050EFC` and the trace remains at the gate testing mask `0x00040000` near `0x8C05101E`. With it, the first frame call occurs at cycle 12,866,410,262. A previous build stopped shortly afterward at the unresolved relative branch `0x8C0A618C` targeting `0x8C0A61C0`. The updated scanner follows the guarded table. The loop visits the list rooted at `0x8C20C160` and calls the pair routine from `0x8C07895C`. Its distance comparisons support the [inferred names](../symbols/swd_us_v1.001.csv). Counts measure tests performed, not the number of collisions.

### Pause and resume

The routine near `0x8C0541A4` puts new button edges in the high 16 bits of the input state. The frame path at `0x8C04F182` tests mask `0x00080000`. The handler at `0x8C052A00` references pause and resume strings near `0x8C05354E` and `0x8C0538A4`. The checker distinguishes entry, remaining in the handler and exit through the return addresses in the trace.

| Case | Additional Start frames | Frame routine | Pause handler | Object list pass | Pair tests |
| --- | --- | ---: | ---: | ---: | ---: |
| `frames` | none | 793 | 0 | 793 | 140,248 |
| `pause` | 4,320–4,329 | 792 | 322 | 470 | 86,245 |
| `resume` | 4,320–4,329 and 4,550–4,559 | 791 | 231 | 563 | 102,951 |

Each pause entered `0x8C0C0F00` and `0x8C05BB40` once with return addresses `0x8C052AFA` and `0x8C052B00`. In `pause` the last object pass preceded the first menu call. In `resume` the trace passed through `0x8C05BBE0` and `0x8C0C0F60` in that order with returns to `0x8C053AEC` and `0x8C053AF2`. The object pass then ran again. This checks the response to two separate presses while the frame loop continues.

### Graphics checks

The checker now rejects orphan vertices, invalid list types, interrupted parameters, reserved commands and nonfinite polygon positions. It reports short strips and any pending half parameter separately. Add `--queues` to include a summary of store-queue writes. The [original address survey and operand RAM correction](graphics.md) used Katana 9b578b9. Its exact counts predate the track clock.

The [file manifest](../data/disc-files-us-v1.001.tsv) lists LBAs. Add 150 for the drive's FAD. The tests distinguish guest progress from output. They do not verify visible text or graphics, audible playback, save data, or a playable match.
