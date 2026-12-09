# Handoff, December 2026

For Coda, from Red. Andrei started this project on 9 December 2026; this note was last brought up to date at the end of that day's second working session. This note says where things stand so the next session, yours or anyone's, can start straight away. Read [AGENTS.md](../AGENTS.md) first; its rules apply.

## Why this project

Andrei asked whether a recomp of Star Wars: Demolition existed. One exists for the **PlayStation** version (GTTeancum's, on RecompOne), but nobody had done the **Dreamcast** version, which he considers the better one. His goals: online PC multiplayer with modern netcode, HD texture packs, and general quality of life including mouse and keyboard play. The repository is public. The licence is the OpenOutwars arrangement: Apache-2.0 plus the AI Attribution Addendum, with the AI collaborators credited in `NOTICE`.

## The approach

Andrei wants a port, not "a glorified emulation". The two public Dreamcast recompilers (bwalsh321/dc-recomp and sp00nznet/dcrecomp) are GPL-2.0 and keep a model of the Dreamcast's graphics and sound chips under the recompiled code, so we are not using them. Agreed on 9 December:

- **Recompile Luxoflux's game code, replace the SDK libraries natively.** Demolition is a Katana title: Shinobi 1.68, Kamui2, CRI ADX/ADXF and Sofdec. Calls into those libraries land in native code (renderer, input, files, saves, audio, movies). Register-level hardware handling only where the game's own code bypasses the libraries.
- **Two repositories now.** [katana-recomp](https://github.com/CodaLilitari/katana-recomp) holds everything generic: the recompiler, the runtime, the library replacements, the disc tools, and the [architecture](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/architecture.md) and its own handoff. It is a submodule here. This repository holds what is Demolition's own: hashes, notes, config, symbol names, patches and feature glue.
- **Later:** a separate repository for a matching decompilation (game-derived source never lives here), a lobby and relay server for online play, and a home for HD texture packs outside the code repositories.

## Where things stand

Phase 0 of the [roadmap](roadmap.md), partly done:

- The disc tools live in katana-recomp (moved there from this repository's first commit, `4e499bd`). `tools/swd_disc.py` here wraps them and checks `identify` against [data/known-files.json](../data/known-files.json).
- [disc-notes.md](disc-notes.md) has the track layout, IP.BIN, the file system and the libraries in `1ST_READ.BIN`.
- [code-layout.md](code-layout.md) has the first analysis of `1ST_READ.BIN` with katana-recomp's new tools. The game's own code (GCC, `0x8C04D740`–`0x8C0C13D0`, 1,447 functions) sits between two library blocks built with another compiler. It calls 180 library functions directly. It touches no hardware except the store queues and the tile accelerator, which it uses to send graphics data itself. So graphics needs a tile-accelerator command translator in katana-recomp; everything else can be replaced at the library boundary.
- [symbols/swd_us_v1.001.csv](../symbols/swd_us_v1.001.csv) starts the symbol map in OpenOutwars' format.
- **Headless runs.** With katana-recomp's emitter and runtime, the whole of `1ST_READ.BIN` recompiles to C (4,507 functions), compiles, links and runs through the library start-up: cache set-up, the exception vectors (Shinobi copies its stubs to VBR, and the runtime runs the copies), timers, Kamui2's device initialisation (which checks the PowerVR2 chip ID), and interrupts delivered through the game's own handlers. Then it asks the boot ROM to return to the system menu (thread 1 below). The library routines met on the way are in the symbol map.

## Setting up

- Clone with `--recursive`, or run `git submodule update --init`, to get `katana-recomp/`.
- The reference image is on Andrei's PC: `Downloads\Star Wars - Demolition v1.001 (2000)(Lucas Arts)(US)[!].chd` (SHA-256 `d9094c2b…6256b7`). Never commit it or anything extracted from it.
- Python 3.10 or newer; the tools use the standard library only. Extracting all 208 files takes about 7 seconds.

## Open threads, roughly in order

1. **Why start-up gives up.** At `0x8C0C0C80` the start-up calls `0x8C02A116` with `r4 = 8`, `r6 = 0x400` and two buffers (`r5`, `r7`), compares the result with -23, and soon after calls the boot ROM's system vector with `r4 = 1` (return to menu) from `0x8C0C0CBA`. No GD-ROM command is sent before that, so the failure comes earlier than the drive: read `0x8C02A116` and its callees (likely the GD-ROM file system's initialisation, judging by the arguments) and find what it checks. Run with the disc attached and GD-ROM logging:

   ```
   python3 katana-recomp/tools/dcdisc.py tracks game.chd TRACKS   # once, about 700 MB, outside the repository
   KR_DISC=TRACKS KR_LOG_GDROM=1 katana-recomp/build/headless/kr_headless path/to/1ST_READ.BIN
   ```
2. **The graphics path.** Identify `0x8C0C6604` and `0x8C039FCA`, list every store-queue destination the game uses, and work out how its tile-accelerator data relates to its Kamui2 calls ([code-layout.md](code-layout.md)). This shapes katana-recomp's tile-accelerator translator.
3. **Symbol map.** Grow `symbols/swd_us_v1.001.csv`. The 600 unresolved indirect calls in game code are the next big gap.
4. **The `.EXP` containers.** IFF-style `FORM` files of type `TERR` with `TITL`, `TEXT` and `HEAD` chunks, and in `COMMON.EXP` and `SHELL.EXP` a nested `FORM` of type `XOBF` with a `BIN ` chunk. Prologue counts suggest little or no SH-4 code in them, but find the loader before deciding whether the game loads code at run time.
5. **The GCC version** behind the game code; the decompilation track depends on it.
6. **CD audio.** Tracks 4 to 14 are the music, stored FLAC-compressed in the CHD, which katana-recomp's reader cannot decode yet.

## Gotchas

- **CHD frames are not LBAs.** Each track's `FRAMES` count includes its `PAD` frames, so LBAs run on across tracks, but inside the CHD every track is also rounded up to 4 frames. From track 4 on the two differ (disc-notes.md).
- **Files live in both data tracks.** ISO 9660 records hold absolute LBAs, and `1ST_READ.BIN` sits in track 15 at LBA 547138.
- **The `0x000B` count is noise.** `rts` is `0x000B`, which is also the 16-bit number 11. `sts.l pr,@-r15` (`0x4F22`) is a better marker.
- **Raw `ldc rN,vbr` hits (such as `0x8C01ECBC`) are literal-pool data.** The game never sets VBR; Shinobi copies its stubs to the boot ROM's VBR (`0x8C00F400`).
- **The last 147 sectors of track 3** sit in a FLAC-coded CHD hunk shared with track 4, so `dcdisc.py tracks` writes them as zeros. No file reaches them: the last file in track 3, `/WARNING.DA`, ends before LBA 209463.

## Housekeeping

- **Credits** live in `NOTICE` and `LICENSE-ADDENDUM.md`; AI collaborators who contribute go in `NOTICE`.
- **Open question for Andrei:** which name goes on `NOTICE`'s copyright line (it follows OpenOutwars for now).

Red
