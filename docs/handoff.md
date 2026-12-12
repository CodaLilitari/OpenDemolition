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
- **Headless startup.** The US V1.001 executable recompiles to 4,487 functions across 16 C files. [The startup checks](startup.md) compare a normal boot, a prompt retry, shell entry and screen changes. Windows and Linux reached identical cycle stops and event counts. Visible output, audible playback and gameplay remain unverified.
- **Discovery.** A scan at Katana [002c9ca](https://github.com/CodaLilitari/katana-recomp/commit/002c9ca5da2036f0ab76b26b20ea328624e092c8) found 609,586 code bytes and 85,012 bytes of literals and tables. It reached two undecodable addresses. Eight distinct unresolved relative-branch sites account for 23 reports, including shared blocks. The earlier survey in [code-layout.md](code-layout.md) remains a dated baseline.

### What changed on 12 December

Kimi's initial headless work got GDFS issuing disc requests and resolved three absolute dispatches. The PowerVR YUV converter now raises completion event 6 after all blocks are written. A diagnostic run recorded 600-block transfers to offsets `0x00400000` and `0x00480000`. The old 17-read plateau followed those transfers.

The later 97,736-byte sound-bank upload was clobbering the driver header because the native driver had not published the sound heap. The [measured first free byte and playback clock](https://github.com/CodaLilitari/katana-recomp/blob/002c9ca5da2036f0ab76b26b20ea328624e092c8/docs/aica.md) let the movie decoder progress with neutral input. Timed presses expose the title, prompt and shell paths independently. The scanner now follows the register write in a taken branch's delay slot and register copies of table entries.

## Setting up

- Clone with `--recursive`, or run `git submodule update --init`, to get `katana-recomp/`.
- Verify your own disc with `python tools/swd_disc.py identify game.chd` (CHD SHA-256 `d9094c2b…6256b7`). Keep game files, exported tracks and generated source local.
- Follow [the build and validation steps](startup.md) with Python 3.10+ and GCC or Clang. Use the matching recursive submodule revision for comparisons.

## Open threads, roughly in order

1. **The first selection stream.** After the three screen handlers, `0x8C06A6C4` polls `0x8C05D440`. Check the DMA at FAD 384294 against the subsequent GETSCD request. The host tracks one request and can lose the read completion. Then examine the stream callbacks from the AICA ring.
2. **Sound and drive requests.** CD playback, the digital response channel, the mixer, and GD-ROM command 40 need further work. Verify every change independently of the scripted movie skip.
3. **The graphics path.** Identify `0x8C0C6604` and `0x8C039FCA`, list every store-queue destination the game uses, and work out how its tile-accelerator data relates to its Kamui2 calls ([code-layout.md](code-layout.md)). This shapes katana-recomp's tile-accelerator translator.
4. **Symbol map.** Grow `symbols/swd_us_v1.001.csv`. Trace the remaining indirect calls and keep inferred names marked as such.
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
