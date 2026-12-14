# The library boundary

On 14 December 2026 Andrei decided that the [design of 9 December](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/architecture.md) stands: OpenDemolition replaces the SDK libraries with native code at the functions the game calls, and does not run them over a model of the Dreamcast. The build that boots today does the second thing. It is the baseline and the reference for what follows, and this page is the list of what has to be replaced.

## The list

[data/library-boundary-us-v1.001.tsv](../data/library-boundary-us-v1.001.tsv) has every function outside the game's own code (`0x8C04D740`–`0x8C0C13D0`) that the game's code calls directly: **186 functions**. Reproduce it from your own boot file with [Katana 786b913](https://github.com/CodaLilitari/katana-recomp/commit/786b913) or later:

```sh
python -B katana-recomp/tools/boundary.py ../dc-work/boot/1ST_READ.BIN --game 0x8C04D740:0x8C0C13D0 --names symbols/swd_us_v1.001.csv --tsv ../dc-work/boundary.tsv
```

| Column | Meaning |
| --- | --- |
| `callers` | Game functions that call it directly |
| `functions`, `code` | Library functions reachable from it through resolved calls, and their instructions |
| `indirect` | Unresolved register-indirect calls and jumps among those functions. Above zero, the reach may be incomplete |
| `hardware` | Hardware blocks those functions address, from literals. A lower bound, and not reviewed by hand: a debug print can put a serial port behind a movie call |

**73 of the 186 have hardware behind them; 113 do not.** The game also makes 655 calls and jumps through registers that this static list cannot follow, so the real boundary may be a little wider.

## By family

The address ranges are where the boundary functions cluster. Names come from the [symbol map](../symbols/swd_us_v1.001.csv). Where the family is a guess from position and the hardware behind it, the table says so.

| Range | Functions | Callers | With hardware | What it is | Plan |
| --- | ---: | ---: | ---: | --- | --- |
| `0x8C01015C`–`0x8C012A7E` | 13 | 14 | 9 | CRI Sofdec: `mwPlyCreate`, `mwPlyInitSofdec` and their neighbours | Native MPEG-1 video with ADX audio |
| `0x8C029000`–`0x8C02FDC4` | 64 | 124 | 30 | Shinobi, by position and by what is behind it: timers, boot-ROM vectors, the clock, interrupt control (a guess). Twelve are stubs that jump through a table | Replace by sub-family: files, controller, system and timing, saves |
| `0x8C039FCA` | 1 | 7 | 0 | `copy_aligned_8` | Stays recompiled |
| `0x8C0C13D0`–`0x8C0C203C` | 15 | 65 | 7 | Start of the upper library block. PowerVR2, tile accelerator and sound RAM behind it: set-up and frame control (a guess). Four table stubs | Replace with graphics and system |
| `0x8C0C39E0`–`0x8C0C6E30` | 27 | 92 | 9 | Kamui2 (a guess): PowerVR2 registers, store queues, the direct texture path. Includes `build_polygon_header` (15 callers) and `0x8C0C48E8` (18 callers) | Native textures and render control. The tile-accelerator translator stays for the lists the game builds itself |
| `0x8C0CD080`–`0x8C0CD8F0` | 21 | 223 | 0 | C library. `rand` at `0x8C0CD3EC` has 90 callers, the most of any library function | Stays recompiled |
| `0x8C0D0734`–`0x8C0D0B1E` | 3 | 3 | 3 | Sound set-up (a guess): sound RAM and timers | Replace with sound |
| `0x8C0D2828`–`0x8C0D6818` | 37 | 47 | 15 | Sound library (a guess): interrupt control, sound RAM and registers | Native mixer |
| `0x8C0D9180`–`0x8C0D9288` | 5 | 108 | 0 | libgcc: block move, division | Stays recompiled |

Functions with no hardware behind them are ordinary code from the same era as the game's. Running them recompiled is not emulation, and they stay. The 73 others, and the stubs once their targets are known, are the work.

## Order

1. **Find out what is behind the stubs and how the boundary is used.** A run-time profile in the trace build (Katana's handoff, thread 1): for each boundary function, how often the 21 cases call it, with which arguments, and which device each call reaches.
2. **Files.** The GD-ROM file system and CRI's ADXF, reached through the Shinobi stubs. Native reads from the disc image; loading becomes instant.
3. **Controller.** Native input state; keyboard, mouse and rebinding build on it.
4. **Sound.** The sound library and ADX, with a native mixer and the CD music from the disc's audio tracks. This is where sound comes from. There will be no mixer on the baseline's sound model.
5. **Movies.** Sofdec.
6. **Graphics.** Kamui2's texture loading and render control. HD texture packs hook in at the texture load.
7. **System and timing.** Frames owned by the runtime, which is what save states and online play need.
8. **Saves.** Memory-unit files on disk.

Each family is finished when the game behaves the same with the replacement as on the baseline (the same files read, the same frames drawn, the same positions frame by frame) and the device model under it can be switched off. The [startup cases](startup.md), the [CPU previews](preview.md) and the [GPU frame check](play.md#what-has-been-checked) are the tools for that comparison. Cycle counts will change and are not the measure.

## What was learned on the way

- **`rand` is the C library's**: `seed = seed * 0x41C64E6D + 0x3039`, returning `(seed >> 16) & 0x7FFF`, with the seed at `0x8C0EBD20`. One seed for the whole game is good news for online play.
- **`0x8C0299D4`** (15 callers) shows what the stubs look like: load an object pointer from `0x8C045198`, return zero if it is null, otherwise jump through the word at offset 88 of that object.
