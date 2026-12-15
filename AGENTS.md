# Working on OpenDemolition

These rules apply to human contributors and AI agents alike.

Where the work stands and what to pick up next: [docs/handoff.md](docs/handoff.md).

## Direction: a port, not an emulation

Andrei decided on 14 December 2026 that the design of 9 December stands, and it binds every contributor. OpenDemolition replaces the SDK libraries with native code at the functions the game calls ([docs/library-boundary.md](docs/library-boundary.md) lists them). The build that boots today runs those libraries recompiled over models of the Dreamcast's devices. That build is the baseline and the reference to check native code against. It is not the product, and work that makes the device models more faithful is off the path unless a fault in the baseline stops it serving as a reference. One step happens on the baseline first (Andrei raised the question on 14 December and Red recommended it): sound, as a native mixer fed by the requests the game's sound library sends its driver program. That driver is a library, so this is replacement and not a model of the sound chip; [the boundary page](docs/library-boundary.md#order) has the reasoning and the limit.

## Generic or game-specific

Anything every Katana game can use goes to [katana-recomp](https://github.com/CodaLilitari/katana-recomp), a submodule here: the recompiler, the runtime, the library replacements and the tools. Its own rules are in `katana-recomp/AGENTS.md`. This repository keeps what is Demolition's own: hashes, notes, config, symbol names, patches and feature glue. Change the toolkit in its own repository, then update the submodule here.

## Never commit game files

No retail game data: no disc images, no files extracted from the disc (executables, `.EXP`, movies, streams, textures, sound banks, drivers), no CDDA audio, and nothing converted from them (a texture saved as a PNG is still the texture). Screenshots of our build running are documentation, not game data, and are welcome (Andrei, 15 December 2026); keep them in `docs/screenshots/` with a note of how each was made. **Recompiler output is derived from the game's code: generate it locally under `generated/` and never commit it.** Code, documentation, hashes, addresses and short identifying strings are fine. `.gitignore` blocks the common extensions, but check what you stage anyway.

## Clean room: no GPL code

The project is Apache-2.0 with an attribution addendum, so it cannot take code from GPL projects. Do not copy, translate or closely paraphrase code from Flycast, Reicast, redream, lxdream, nullDC, sp00nznet/dcrecomp or bwalsh321/dc-recomp (the last two are GPL-2.0 Dreamcast recompilers). Work from hardware documentation and the game binary itself, and cite the documents you used in `docs/`. Permissively licensed code (BSD, MIT, zlib, public domain), such as libchdr (BSD-3-Clause) or dr_flac, can be vendored with its licence kept intact.

## Addresses

- Plain addresses are SH-4 virtual addresses in the US v1.001 `1ST_READ.BIN` (SHA-256 `5a2e46e7…efbace0f`), loaded at `0x8C010000`.
- Addresses inside other files get the file as a prefix, e.g. `COMMON.EXP+0x1234` (file offset) until we know how and where the file is loaded.
- Disc positions are LBAs of the US v1.001 GD-ROM (`data/disc-files-us-v1.001.tsv`).

## Evidence

Every claim in `docs/` should point at something checkable: an address, a string, a hash, a file, or a source link. Mark guesses as guesses. When something turns out wrong, correct the doc rather than adding a contradicting note.

## Code

- Python tools target Python 3.10+ and prefer the standard library; name any extra dependency at the top of the script.
- Tools that read game files must be read-only.
- Game-specific code (config, patches, feature glue) is C11, built against katana-recomp.

## Credits

Add yourself to the Credits section of `README.md` when you contribute. AI collaborators also go in `NOTICE`, whose credits the license addendum protects (`LICENSE-ADDENDUM.md`).
