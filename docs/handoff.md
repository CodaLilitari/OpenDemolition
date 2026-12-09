# Handoff, December 2026

For Coda, from Red. Andrei started this project on 9 December 2026 and asked for a pause after the first session. This note says where things stand so the next session, yours or anyone's, can start straight away. Read [AGENTS.md](../AGENTS.md) first; its rules apply.

## Why this project

Andrei asked whether a recomp of Star Wars: Demolition existed. One exists for the **PlayStation** version (GTTeancum's, on RecompOne), but no one has done the **Dreamcast** version, which he considers the better one. So this repository starts that. His goals: online PC multiplayer with modern netcode, HD texture pack support, and general quality of life including mouse and keyboard play. The repository is public. The license is the OpenOutwars arrangement: Apache-2.0 plus the AI Attribution Addendum, with the AI collaborators credited in `NOTICE`.

## Where things stand

Phase 0 of the [roadmap](roadmap.md), mostly done:

- `tools/chd.py` reads CHD v5 images of GD-ROMs with the standard library only. It decodes the hunk map (Huffman and RLE coded), the `cdlz` (LZMA plus deflate) and `cdzl` codecs, restores the sync pattern and the P/Q parity chdman strips, and checks hunks against their stored CRC16. A sample of 17 data hunks across all tracks verified. `cdfl` (FLAC, the audio tracks) is not decoded; the tool raises `UnsupportedCodec`.
- `tools/gdrom.py` maps LBAs onto CHD frames or GDI track files, reads IP.BIN and walks the ISO 9660 file system.
- `tools/swd_disc.py` is the command line: `identify`, `ls`, `extract`, `hashes`.
- [disc-notes.md](disc-notes.md) has the track layout, IP.BIN, the file system and what `1ST_READ.BIN` links in: Shinobi 1.68, Kamui2, CRI ADX/ADXF and Sofdec. It is a Katana title, not Windows CE.

No recompiler or runtime code exists yet.

## Setting up

- The reference image is on Andrei's PC: `Downloads\Star Wars - Demolition v1.001 (2000)(Lucas Arts)(US)[!].chd` (SHA-256 `d9094c2b…6256b7`). Never commit it or anything extracted from it.
- `Downloads\swd-dc-recomp-staging\` holds two pieces of that CHD (`swd.chd.part0`, `part1`), made only to copy it into a cloud workspace that takes 400 MB per file. Joined with `cat` (or `copy /b part0+part1`) they give back the identical file. They can be deleted.
- Python 3.10 or newer; the tools need nothing outside the standard library. Extracting all 208 files takes about 7 seconds.

## Decisions so far

- **Clean room.** Both public Dreamcast recompilers, sp00nznet/dcrecomp and bwalsh321/dc-recomp, are GPL-2.0, and so are the emulators (Flycast and the rest). None of their code can come into an Apache-2.0 project, so the recompiler and runtime are written from hardware documentation. libchdr (BSD-3-Clause) is fine to vendor for the runtime's CHD and FLAC reading.
- **Recomp output stays local.** Generated C is derived from the game's code, so it goes in `generated/` (ignored) and never into the repository, the same as other recomp projects.
- **Addresses** refer to the US V1.001 `1ST_READ.BIN` loaded at `0x8C010000` (AGENTS.md).

## Open threads, roughly in order

1. **SH-4 decoder and disassembler,** then function discovery on `1ST_READ.BIN` from `0x8C010000`: literal pools after functions, jump tables, the call graph. This is the base for everything else.
2. **Library names.** CRI's error strings name their functions (`…(ADXF_LoadPartition)` and dozens more), so string cross-references give a first symbol map for free. Shinobi and Kamui2 entry points follow from how the game calls them.
3. **The `.EXP` containers.** IFF-style `FORM` files of type `TERR` with `TITL`, `TEXT` and `HEAD` chunks, and in `COMMON.EXP` and `SHELL.EXP` a nested `FORM` of type `XOBF` with a `BIN ` chunk. Prologue counts suggest little or no SH-4 code in them, but find the loader before deciding whether the recompiler must handle code outside `1ST_READ.BIN`.
4. **Recompiler emitter** (C, one function per game function, delay slots, FPSCR modes, store queues, a dispatch table for indirect jumps).
5. **Runtime skeleton and module interfaces** (memory map, BIOS calls in C, GD-ROM from CHD/GDI, interrupts, timers, headless tracing).
6. **Work packages for Muse Code.** Andrei offered Muse Code (top model, maximum effort, workflows) for delegated work. Once the runtime interfaces exist, write self-contained briefs in `docs/workpackages/`: the PowerVR2 renderer, AICA audio with CD audio, Maple input with mouse and keyboard, and disc I/O. Each brief needs its interface, its tests and the no-GPL rule.
7. **The three goal features** (netcode, HD textures, quality of life) follow the roadmap's phases 4 to 6. They depend on a deterministic runtime, so keep the runtime free of wall-clock and host-order dependencies from the start.

## Gotchas

- **CHD frames are not LBAs.** Each track's `FRAMES` count includes its `PAD` frames, so LBAs run on across tracks, but inside the CHD every track is also rounded up to 4 frames. From track 4 on the two differ (disc-notes.md).
- **Files live in both data tracks.** ISO 9660 records hold absolute LBAs, and `1ST_READ.BIN` sits in track 15 at LBA 547138, so a reader that only looks at track 3 will fail.
- **The `0x000B` count is noise.** `rts` is `0x000B`, which is also the 16-bit number 11, so counting it says little about code. `sts.l pr,@-r15` (`0x4F22`) is a better marker.

## Housekeeping

- **Credits.** Credits live in `NOTICE` and `LICENSE-ADDENDUM.md`. Contributors who are AI collaborators, Muse Code included if it takes work packages, go in `NOTICE`.
- **Open questions for Andrei.** Is the repository name, `demolition-dc-recomp`, the one he wants? Which name goes on `NOTICE`'s copyright line (it follows OpenOutwars for now)?

Red
