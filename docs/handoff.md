# Handoff, December 2026

For Coda, from Red. Andrei started this project on 9 December 2026 and paused it after the first session. This note says where things stand so the next session, yours or anyone's, can start straight away. Read [AGENTS.md](../AGENTS.md) first; its rules apply.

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
- **First headless run.** With katana-recomp's emitter and minimal runtime, the whole of `1ST_READ.BIN` recompiles to C (4,507 functions), compiles, links and runs through the Katana start-up (cache set-up, exception vectors, timers) into Kamui2's device initialisation. There it waits for a vertical-blank interrupt, which the runtime cannot deliver yet. Run it with `katana-recomp/tools/headless.sh path/to/1ST_READ.BIN`.

## Setting up

- Clone with `--recursive`, or run `git submodule update --init`, to get `katana-recomp/`.
- The reference image is on Andrei's PC: `Downloads\Star Wars - Demolition v1.001 (2000)(Lucas Arts)(US)[!].chd` (SHA-256 `d9094c2b…6256b7`). Never commit it or anything extracted from it.
- Python 3.10 or newer; the tools use the standard library only. Extracting all 208 files takes about 7 seconds.

## Open threads, roughly in order

1. **Interrupts and timing in katana-recomp** (its handoff, threads 1 and 2), which is where the headless run stops now.
2. **The graphics path.** Identify `0x8C0C6604` and `0x8C039FCA`, list every store-queue destination the game uses, and work out how its tile-accelerator data relates to its Kamui2 calls ([code-layout.md](code-layout.md)). This shapes katana-recomp's tile-accelerator translator.
3. **Symbol map.** Grow `symbols/swd_us_v1.001.csv`. The 600 unresolved indirect calls in game code are the next big gap.
4. **The `.EXP` containers.** IFF-style `FORM` files of type `TERR` with `TITL`, `TEXT` and `HEAD` chunks, and in `COMMON.EXP` and `SHELL.EXP` a nested `FORM` of type `XOBF` with a `BIN ` chunk. Prologue counts suggest little or no SH-4 code in them, but find the loader before deciding whether the game loads code at run time.
5. **The GCC version** behind the game code; the decompilation track depends on it.
6. **Bring-up,** once katana-recomp's recompiler and runtime core exist ([roadmap](roadmap.md), phase 1).

## Gotchas

- **CHD frames are not LBAs.** Each track's `FRAMES` count includes its `PAD` frames, so LBAs run on across tracks, but inside the CHD every track is also rounded up to 4 frames. From track 4 on the two differ (disc-notes.md).
- **Files live in both data tracks.** ISO 9660 records hold absolute LBAs, and `1ST_READ.BIN` sits in track 15 at LBA 547138.
- **The `0x000B` count is noise.** `rts` is `0x000B`, which is also the 16-bit number 11. `sts.l pr,@-r15` (`0x4F22`) is a better marker.

## Housekeeping

- **Credits** live in `NOTICE` and `LICENSE-ADDENDUM.md`; AI collaborators who contribute go in `NOTICE`.
- **Open question for Andrei:** which name goes on `NOTICE`'s copyright line (it follows OpenOutwars for now).

Red
