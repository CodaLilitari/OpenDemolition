# Code layout of 1ST_READ.BIN (US V1.001)

The first survey used Katana on 9 December 2026. The repeat scan below
uses the same US V1.001 boot executable at `0x8C010000`
([SHA-256](../data/known-files.json) `5a2e46e7…efbace0f`).
Function counts are candidates. Pointer and gap scans can admit data,
and computed branches can hide code.

## Repeat scan on 12 December 2026

From the [recursive checkout](../README.md#bring-your-own-disc), use
the executable from [the build guide](startup.md#build-once) and
[Katana fba99a7](https://github.com/CodaLilitari/katana-recomp/commit/fba99a7c20e0dc6f27e843910bc6b25d930e0557).
Keep the reports in your local work directory.

```sh
python -B katana-recomp/tools/sh4scan.py ../dc-work/boot/1ST_READ.BIN --json ../dc-work/functions.json
python -B katana-recomp/tools/strxref.py ../dc-work/boot/1ST_READ.BIN --names ../dc-work/names.csv
python -B katana-recomp/tools/hwscan.py ../dc-work/boot/1ST_READ.BIN --names ../dc-work/names.csv --tsv ../dc-work/hardware.tsv
```

| Measurement | Result |
| --- | ---: |
| Discovered function entries | 4,480 |
| Distinct instruction addresses | 305,347 |
| Bytes classified as code | 610,694 |
| Bytes classified as literals or tables | 85,127 |
| Relative table records / distinct relative branch sites | 201 / 192 |
| Absolute table records / distinct absolute branch sites | 3 / 3 |
| Unresolved JSR / JMP records | 1,472 / 81 |
| Undecodable addresses reached | 2 |
| Name candidates from strings | 32 |
| Hardware-site rows before manual review | 1,331 |

The function list splits into one starting entry, 2,533 call targets,
150 tail targets, 943 pointer candidates and 853 gap-scan candidates.
A function can share a tail with another function. The command counts
table records per function. To count distinct branch sites, take the
union of the keys in each function's `braf_targets` or
`absolute_tables` in [the analysis result](https://github.com/CodaLilitari/katana-recomp/blob/fba99a7c20e0dc6f27e843910bc6b25d930e0557/recomp/sh4/analysis.py).

Filtering `functions.json` to entries from `0x8C04D740` inclusive to
`0x8C0C13D0` exclusive gives **1,459 candidate game functions**.
Taking the union of their `calls` arrays gives 78 destinations in the
lower library range and 103 in the upper range. Count the five libgcc
destinations separately. The 655 unresolved JSR records in the game
range refer to 632 distinct instruction addresses. None of these counts
proves that every candidate executes.

## Original survey on 9 December 2026

The following sections preserve the original analyst's counts and
compiler inferences. The executable stayed the same as the scanner
changed.

### Code and data

| Range | Contents | Evidence |
| --- | --- | --- |
| `0x8C010000`–`0x8C04D740` | start-up code and libraries: CRI Sofdec and ADX, Shinobi parts | CRI error strings name functions here (`mwPlyCreate` at `0x8C010B50` … `ADXF_GetFileRange` at `0x8C02749E`); `0x8C010080` references the Shinobi banner |
| `0x8C040804`–`0x8C04D0A0` | data inside the text section: a pointer table, CRI strings, three zero-filled blocks (about 23 KB) | no decodable code; strings such as `E2012 mwPlyCreate:can't create SFD` at `0x8C040AB8` |
| `0x8C04D740`–`0x8C0C13D0` | **the game's own code (Luxoflux)**: 1,447 functions, about 337 KB | a different compiler style throughout (below); references every game string (VMU messages, `MOVIES\LUCAS.SFD`, `%s\%s.SFD`) |
| `0x8C0C13D0`–`0x8C0D9000` | libraries: Kamui2 (graphics), more Shinobi, C library | `0x8C0C3CDE` references the `KAMUI2 Copyright (C) NEC Corporation 1999` banner, `0x8C0CCEE8` the `KAMUI-Darkness` one |
| `0x8C0D9180`–`0x8C0D9300` | GCC's libgcc helpers | block move at `0x8C0D9232`, FPU-based division at `0x8C0D924E` |
| `0x8C0DA5AC` onwards | data (about 2.9 MB) | no code reached past `0x8C0E9132` |

Discovery found 4,403 functions and 603 KB of code: 1,447 in the game, 2,940 in the libraries, 16 libgcc helpers.

### Two compilers

The game and the libraries were built with different compilers, which is what draws the boundaries above so sharply:

- **Game code** saves callee-saved registers in ascending order starting at `r8` (`mov.l r8,@-r15; mov.l r9,@-r15; …; sts.l pr,@-r15`) and calls GCC's libgcc helpers (the division helper at `0x8C0D924E` from 30 functions, the block move at `0x8C0D9232` from 69 call sites, all in the game range). That is GCC's SH code. Which GCC version is still open.
- **Library code** saves them in descending order starting at `r14` and never calls the libgcc helpers. That fits Hitachi's SHC compiler, which Sega shipped with the Katana SDK, but it is a guess from style alone.
- No function in `0x8C04D740`–`0x8C0C13D0` has the library style, and only a handful of functions outside it have the game style.

### The library boundary

Game code calls **180 distinct library functions** directly: 77 in the low library range (CRI and Shinobi) and 103 in the high one (Kamui2, Shinobi, C library), plus 5 libgcc helpers. That is the boundary the native replacements have to cover. Another 600 calls in game code go through registers that are not resolved yet (the game's own function tables, and possibly library calls through pointers). Libraries call into game code directly only once; callbacks registered through pointers are not counted yet.

### Hardware the game's own code touches

From `tools/hwscan.py`, after its filters for masks and floats. The libraries account for everything else.

| Hardware | Game functions | Library functions | Notes |
| --- | --- | --- | --- |
| SH-4 store queues (`0xE0000000`) | 51 | 15 | the game fills store queues itself |
| QACR0/QACR1 (store-queue target) | 26 | 24 | set from a destination address, e.g. `0x8C04EB00` |
| cache arrays and cache-block operations | 38 / 48 | 12 / 30 | `pref` flushes the store queues; `ocbwb`/`ocbi` keep the cache coherent around transfers |
| tile accelerator FIFO (`0x10000000`) | 14 | 14 | polygon data sent straight to the PowerVR2's tile accelerator |
| video RAM, TA texture path | up to 18 | a few | several hits are masks or division constants (`0x13F3FFFF`, `0x91A2B3C5`); to verify one by one |
| interrupt and DMA control, timers, BIOS calls, AICA, Maple, PowerVR registers | **0** | 20, 19, 15, 4, 1, 5 | only the libraries touch these |

A typical case, `0x8C04EB00`: it calls the Kamui2-range function `0x8C0C6604`, sets QACR0 and QACR1 to the top bits of a destination taken from a table, builds the matching store-queue address, fills the queue through the library function `0x8C039FCA`, and flushes it with `pref`.

## What this means for the port

- **As expected, timing, interrupts, the disc, input, saves and sound stay behind the libraries** (Shinobi, CRI, Kamui2), so native replacements at that boundary cover them.
- **Graphics does not.** Like the PlayStation version, the game drives the graphics hardware partly itself: it pushes tile-accelerator data through the store queues alongside its Kamui2 calls. The runtime therefore needs a **tile-accelerator command translator**: store-queue writes and flushes into the TA's parameter format, and from there to modern GPU draw calls. That is a renderer that reads the console's display-list format, as RT64 does for N64 recompilations, not an emulation of the chip's timing. HD textures, resolution and widescreen hook into it there.
- **12 December follow-up.** The [store-queue survey](graphics.md) covers the header builder at `0x8C0C6604`, the copy routine at `0x8C039FCA` and all observed flush destinations in eight runs. The indirect calls in the original survey still need individual checks.


## Level resources and update loop

The eight filename pointers at `0x8C0E54E8` are inputs to the [level reader](containers.md). Timed input reaches all eight without replacing table entries. The [arena checks](arenas.md) distinguish different numbers of object passes inside the same frame routine. The [movement checks](motion.md) sample two transforms after the input handler at `0x8C083740`.
