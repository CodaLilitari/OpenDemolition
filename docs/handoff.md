# Handoff, December 2026

For the next contributor. Andrei started this project on 9 December 2026; Kimi worked on startup on 10 December and Coda checked the results on 12 December. It says where things stand so the next session can start straight away. Read [AGENTS.md](../AGENTS.md) first; its rules apply.

## Why this project

Andrei asked whether a recomp of Star Wars: Demolition existed. One exists for the **PlayStation** version (GTTeancum's, on RecompOne), but nobody had done the **Dreamcast** version, which he considers the better one. His goals: online PC multiplayer with modern netcode, HD texture packs, and general quality of life including mouse and keyboard play. The repository is public. The licence is the OpenOutwars arrangement: Apache-2.0 plus the AI Attribution Addendum, with the AI collaborators credited in `NOTICE`.

## The approach

Andrei wants a port, not "a glorified emulation". The two public Dreamcast recompilers (bwalsh321/dc-recomp and sp00nznet/dcrecomp) are GPL-2.0 and keep a model of the Dreamcast's graphics and sound chips under the recompiled code, so we are not using them. Agreed on 9 December:

- **Recompile Luxoflux's game code, replace the SDK libraries natively.** Demolition is a Katana title: Shinobi 1.68, Kamui2, CRI ADX/ADXF and Sofdec. Calls into those libraries land in native code (renderer, input, files, saves, audio, movies). Register-level hardware handling only where the game's own code bypasses the libraries.
- **Two repositories now.** [katana-recomp](https://github.com/CodaLilitari/katana-recomp) holds everything generic: the recompiler, the runtime, the library replacements, the disc tools, and the [architecture](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/architecture.md) and its own handoff. It is a submodule here. This repository holds what is Demolition's own: hashes, notes, config, symbol names, patches and feature glue.
- **Later:** a separate repository for a matching decompilation (game-derived source never lives here), a lobby and relay server for online play, and a home for HD texture packs outside the code repositories.

## Where things stand

- The disc tools live in katana-recomp (moved there from this repository's first commit, `4e499bd`). `tools/swd_disc.py` here wraps them and checks `identify` against [data/known-files.json](../data/known-files.json).
- [disc-notes.md](disc-notes.md) has the track layout, IP.BIN, the file system and the libraries in `1ST_READ.BIN`.
- [code-layout.md](code-layout.md) has the first analysis of `1ST_READ.BIN` with katana-recomp's tools. The game's own code (GCC, `0x8C04D740`–`0x8C0C13D0`, 1,447 functions) sits between two library blocks built with another compiler. It calls 180 library functions directly. It touches no hardware except the store queues and the tile accelerator, which it uses to send graphics data itself. So graphics needs a tile-accelerator command translator in katana-recomp; everything else can be replaced at the library boundary.
- [symbols/swd_us_v1.001.csv](../symbols/swd_us_v1.001.csv) starts the symbol map in OpenOutwars' format.
- **Headless startup.** The US v1.001 boot executable recompiles to 4,487 functions in 16 C files (30.5 MB). Both Windows Clang and Linux GCC builds now get past the first YUV wait. The last verified point is still inside startup. No run has demonstrated visible logo playback, audio output, a menu or gameplay.
- GDFS issues disc reads. Absolute jump tables resolve the dispatches at `0x8C0CF15C`, `0x8C0CF168` and `0x8C0CF204`. Resumable calls and loop polls let the interrupt handler return to the correct instruction. Type-1 GETSCD returns a zeroed 14-byte placeholder. The runtime provides a deterministic clock, a [Maple controller](https://github.com/CodaLilitari/katana-recomp/blob/f23303135c35a42f6fcc0f1bbb9b80f0ac275f81/docs/maple.md) and [AICA request transport](https://github.com/CodaLilitari/katana-recomp/blob/f23303135c35a42f6fcc0f1bbb9b80f0ac275f81/docs/aica.md). Kimi's earlier frame-56 null call and queue-full failure did not recur.

### Disc-backed checks on 12 December

The [pinned toolkit](https://github.com/CodaLilitari/katana-recomp/blob/f23303135c35a42f6fcc0f1bbb9b80f0ac275f81/docs/handoff.md) was tested against the CHD and boot hashes in [known-files.json](../data/known-files.json). Freshly exported data tracks reproduced the boot file at LBA 547138. All output stayed outside the repositories.

- Before the converter fix, the last 256 traced entries were all `0x8C0CA6D8`, with `PR=0x8C0D8AE6`. Raising bit 18 alongside DMA completion did not release that poll. The [YUV converter](https://github.com/CodaLilitari/katana-recomp/blob/f23303135c35a42f6fcc0f1bbb9b80f0ac275f81/docs/yuv.md) now raises bit 6 only after the configured blocks have been written. A diagnostic build recorded two 600-block transfers with control `0x00001D13`, to texture offsets `0x00400000` and `0x00480000`, at cycles 209,822,430 and 214,025,582.
- Two Windows runs with `KR_TRACE`, `KR_DISC`, `KR_LOG_GDROM=1` and `KR_TIMEOUT=20` issued the same 17 DMA read requests. Both read from `/MOVIES/LUCAS.SFD` starting at FAD 532002 (LBA 531852). The last logged request was FAD 532454 for 21 sectors. See the [disc file table](../data/disc-files-us-v1.001.tsv). The neutral run stopped at `PR=0x8C0BE888`. The `KR_MAPLE_START=1` run supplied Start on exactly one poll and stopped at `PR=0x8C011B48`.
- A Linux run with Start and an eight-second timeout stopped at `PR=0x8C011A74`. All three runs ended in the diagnostic timeout (exit 3). The stop samples depend on host speed. They do not establish a specific blocking instruction or that the game acted on Start.

## Setting up

- Clone with `--recursive`, or run `git submodule update --init`, to get `katana-recomp/`.
- Verify your own disc with `python tools/swd_disc.py identify game.chd` (CHD SHA-256 `d9094c2b…6256b7`). Keep game files, exported tracks and generated source local.
- Python 3.10 or newer; the tools use the standard library only. Extracting all 208 files takes about 7 seconds.

## Open threads, roughly in order

1. **Trace what happens after the first two YUV transfers.** Check the next request expected after FAD 532454, the polling around `0x8C011A74` and `0x8C011B48`, and progress in the audio response path. Identify the condition that allows a new frame to be submitted before assuming which service is missing.
2. **AICA effects and GD-ROM details.** Request transport works through wraparound and replacement driver images, but audio effects, response streaming and external interrupts remain pending. `0xA0702C00`, `0xA07028B4` and several `0xA0703xxx` registers still have no functional behavior. GD-ROM command 40 is unimplemented but non-fatal through the reads observed so far.
3. **The graphics path.** Identify `0x8C0C6604` and `0x8C039FCA`, list every store-queue destination the game uses, and work out how its tile-accelerator data relates to its Kamui2 calls ([code-layout.md](code-layout.md)). This shapes katana-recomp's tile-accelerator translator.
4. **Symbol map.** Grow `symbols/swd_us_v1.001.csv`. The 600 unresolved indirect calls in game code are the next big gap.
5. **The `.EXP` containers.** IFF-style `FORM` files of type `TERR` with `TITL`, `TEXT` and `HEAD` chunks, and in `COMMON.EXP` and `SHELL.EXP` a nested `FORM` of type `XOBF` with a `BIN ` chunk. Prologue counts suggest little or no SH-4 code in them, but find the loader before deciding whether the game loads code at run time.
6. **The GCC version** behind the game code; the decompilation track depends on it.
7. **CD audio.** Tracks 4 to 14 are the music, stored FLAC-compressed in the CHD, which katana-recomp's reader cannot decode yet.

## Gotchas

- **CHD frames are not LBAs.** Each track's `FRAMES` count includes its `PAD` frames, so LBAs run on across tracks, but inside the CHD every track is also rounded up to 4 frames. From track 4 on the two differ (disc-notes.md).
- **Files live in both data tracks.** ISO 9660 records hold absolute LBAs, and `1ST_READ.BIN` sits in track 15 at LBA 547138.
- **The `0x000B` count is noise.** `rts` is `0x000B`, which is also the 16-bit number 11. `sts.l pr,@-r15` (`0x4F22`) is a better marker.
- **Raw `ldc rN,vbr` hits (such as `0x8C01ECBC`) are literal-pool data.** The game never sets VBR; Shinobi copies its stubs to the boot ROM's VBR (`0x8C00F400`).
- **The last 147 sectors of track 3** sit in a FLAC-coded CHD hunk shared with track 4, so `dcdisc.py tracks` writes them as zeros. No file reaches them: the last file in track 3, `/WARNING.DA`, ends before LBA 209463.

## Housekeeping

- **Credits** live in `NOTICE` and `LICENSE-ADDENDUM.md`; AI collaborators who contribute go in `NOTICE`.
- **Open question for Andrei:** which name goes on `NOTICE`'s copyright line (it follows OpenOutwars for now).

Red, with updates by Kimi and Coda
