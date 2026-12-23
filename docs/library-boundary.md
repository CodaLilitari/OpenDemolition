# The library boundary

On 14 December 2026 Andrei decided that the [design of 9 December](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/architecture.md) stands: OpenDemolition replaces the SDK libraries with native code at the functions the game calls, and does not run them over a model of the Dreamcast. The build that boots today does the second thing. It is the baseline and the reference for what follows, and this page is the list of what has to be replaced.

What has been replaced since, and what was found out about it, is on [another page](libraries.md).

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

## What the runs show

The static list cannot see through the table stubs or follow function pointers, and it says nothing about use. So on 14 December the trace runner gained a [run-time profile](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/headless.md#profiling-the-library-boundary). [data/boundary-profile-us-v1.001.tsv](../data/boundary-profile-us-v1.001.tsv) is its result over all [21 scripted cases](startup.md). Reproduce it with a trace runner built from [Katana 052f485](https://github.com/CodaLilitari/katana-recomp/commit/052f485) or later:

```sh
python -B tools/profile_boundary.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks ../dc-work/profile
```

**185 library functions were called from the game's code. 57 of them ended up touching a device.** Of the 186 functions on the static list, the runs called 152. The 33 others they reached are mostly what the stubs jump on to. The 21 cases cover start-up, the menus, loading and driving in eight arenas; they do not cover saving, the options screens, multiplayer or the end of a match, so "never called" means "not in these runs".

### What the game's own code touches itself

This is the part of the hardware that stays, because the game's code and not a library writes to it. Thirty game functions do so, and they touch four things:

| What | Game functions | Accesses in the 21 runs |
| --- | ---: | ---: |
| The tile accelerator, through store queues: the game builds its own polygon lists | 17 | 333,794,947 blocks of 32 bytes |
| The two registers that aim the store queues (QACR0 and QACR1) | 19 | 9,472,362 |
| The frame buffer: `0x8C057EC0` reads the frame on display (640×480) back into main memory | 1 | 5,683,200 reads of 32 bits: 37 frames |
| The cache control register, at start-up | 3 | 132 |

The game's code reads or writes no PowerVR2 register, no sound hardware, no controller port, no disc drive, no timer and no interrupt register. All of that sits behind library calls. So the native port keeps a translator for tile-accelerator lists and a way to give the game its last frame back, and nothing else of the console. `0x8C057EC0` is a screen capture, not a picture: it copies the frame on display from video memory into main memory, setting each pixel's alpha bit, and the game draws the copy as a texture while the next screen starts. It tilts away after the memory-unit question and folds down when a level begins. Until 15 December 2026 the play build drew its frames only on the GPU, so the copy was black; since Katana [bbdd584](https://github.com/CodaLilitari/katana-recomp/commit/bbdd584) the GPU's frame is written into video memory when the game reads it. (An earlier reading of this table took the function to write a picture; a debug build that printed the copy's addresses showed it reads `0xA556A000`, the frame buffer, and writes to `0x8CADAA00`, main memory.)

### Calls back into the game

| Function | Called from | Times | What it appears to be |
| --- | --- | ---: | --- |
| `0x8C04EA60` | start-up code at `0x8C0100A4` | once per run | The game's entry point |
| `0x8C04DA00` | interrupt handling | 86,367 | Once per vertical blank |
| `0x8C04DAA0` | interrupt handling | 69,424 | Once per finished render. The game registers it through `0x8C0C6358` |
| `0x8C04DBA0` | interrupt handling | 1,429 | Not yet identified |
| `0x8C05B420` | the sound library at `0x8C0D5AA2` | 583 | A sound's end-of-play callback, passed to `0x8C0D5954` and `0x8C0D5BC0` |
| `0x8C0B9100` | the system library at `0x8C02F21E` | once per run | Not yet identified |

Six callbacks is a small surface. A native sound or graphics replacement has to make the same calls at the same points in a frame.

### Files

The stubs resolve to a file-system library at `0x8C02A38A`–`0x8C02ABE2`, and the arguments name it. `0x8C0298AE` is called with `"SHELL"` (change directory). `0x8C029906` is called with `"RESOURCE.TBL"` (open). `0x8C0292B4` is not a stub: the game calls it directly, 6,272 times, and it read 114,131 of the 119,977 sectors that calls from the game's code read (read sectors from an open file into a buffer). `0x8C0299BC` and `0x8C0299D4` were called 61,497 and 68,897 times; behind them are drive calls and no sector reads, which looks like polling while a read is in flight. The descriptions in brackets are readings of the arguments, not confirmed function names.

Two functions are called far more often than anything else: `0x8C0295D4` 435,879,199 times and `0x8C0C3C4C` 1,472,985,439 times, almost never reaching a device. Counts like that can only come from waiting loops, for a read or for the next frame; which loop waits for what is still to be read from the code. A native port turns each of those loops into one real wait.

### Sound

The game called 38 functions of the sound library, and every sampled call came from one stretch of game code, `0x8C05B2B2`–`0x8C05D282`: the game's own sound module. The arguments show the shape of the interface. The descriptions are readings of those arguments and of the devices behind each call, not confirmed names:

- **Set-up.** `0x8C0D0A1C` and `0x8C0D0B1E` load `audio64.drv`; `0x8C0D3A02` installs it (19,180 bytes) and is the only call that writes sound-chip registers.
- **Sample memory.** `0x8C0D43EC` reserves sound memory and `0x8C0D330C` copies a bank into it (the first is the 97,736-byte shell bank).
- **Voices.** `0x8C0D5524` starts a sample from sound memory (1,606 calls). `0x8C0D5876` and `0x8C0D58C8` were called about 780,000 times each, from one or two places, with a voice and a small number (`0x61` and `0x40` in the samples): they look like level and pan, set again every frame. `0x8C0D57F0` (19,013 calls) takes a large number that looks like a playback rate.
- **Streams.** `0x8C0D6490` opens a file by name (`WVSH004.STA`), and `0x8C0D6818` (3,253 calls) reads from the disc and writes sound memory: streamed audio besides the CD music.

After set-up, none of them writes a sound-chip register. They write sound memory, which holds the sample data and the driver's request ring.

### Movies, and work done in interrupts

The game calls the movie player once per movie to start it (`0x8C011068` with `"LUCAS.SFD"`), not once per frame. The decoding, the colour conversion and the drawing happen in the libraries' own interrupt work: 6,553,200 colour-conversion blocks and 13,694 sectors read there over the 21 runs. The same holds for controller polling and the file-system server. So "replace the libraries" means replacing their per-frame servers too, not only the functions the game calls.

## Order

1. ~~Find out what is behind the stubs and how the boundary is used.~~ Done: see above.
2. **Sound, on the baseline first.** Andrei asked on 14 December whether to finish sound on the baseline before replacing libraries, and that is the order now. The baseline's sound code stands in for `AUDIO64.DRV`, the game's sound driver program, at the request ring the sound library writes to. A native mixer fed by those requests replaces a library, not a chip. It runs on the game's virtual clock, so a scripted case renders the same audio every time and can be checked like a frame. With it come the sample decoders, the CD music from the disc's audio tracks, and output through SDL3. It stops short of the chip: no ARM interpreter, no chip registers, no DSP. Later the same mixer moves under the 38 functions above, and the ring goes away.
3. **Files.** The file system above and CRI's ADXF. Native reads from the disc image; loading becomes instant. [files.md](files.md) has the map of what the game and the other libraries ask of it. Since 14 December Katana has the native library and it gives the game's own library's answers in every one of 436 million calls of the 21 cases; the game is not switched over to it yet, because the scripted cases cannot yet tell a faster load from a fault.
4. **Controller.** Native input state; keyboard, mouse and rebinding build on it.
5. **Movies.** Sofdec.
6. **Graphics.** Kamui2's texture loading and render control. Texture packs did not have to wait for it: since 15 December Katana's GPU translator draws a pack's image wherever the decoded texture's digest matches ([play.md](play.md#texture-packs)).
7. **System and timing.** Frames owned by the runtime, which is what save states and online play need.
8. **Saves.** Memory-unit files on disk. On the baseline since 15 December: Katana's memory unit under the game's own save library, which creates and loads the save. Replaced the same day by [Katana's native save library](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/backup.md) in builds with `native/backup-us-v1.001.csv`, which make the same unit byte for byte. [saves.md](saves.md) has the save file, the game's memory-unit manager and the library's entry points.

Each family is finished when the game behaves the same with the replacement as on the baseline (the same files read, the same frames drawn, the same positions frame by frame) and the device model under it can be switched off. The [startup cases](startup.md), the [CPU previews](preview.md) and the [GPU frame check](play.md#what-has-been-checked) are the tools for that comparison. Cycle counts will change and are not the measure. For sound, Coda listens: her model has heard audio natively since 11 December 2026.

## What was learned on the way

- **`rand` is the C library's**: `seed = seed * 0x41C64E6D + 0x3039`, returning `(seed >> 16) & 0x7FFF`, with the seed at `0x8C0EBD20`. One seed for the whole game is good news for online play.
- **`0x8C0299D4`** (15 callers) shows what the stubs look like: load an object pointer from `0x8C045198`, return zero if it is null, otherwise jump through the word at offset 88 of that object.
