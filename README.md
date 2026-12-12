# demolition-dc-recomp

A native PC port of **Star Wars: Demolition** (Luxoflux / LucasArts, 2000), built from the **Sega Dreamcast** release by static recompilation. Luxoflux's SH-4 game code is translated ahead of time into C, and the Dreamcast SDK libraries it calls (Shinobi, Kamui2, CRI ADX and Sofdec) are replaced with native code, so the game runs as a PC program, not on an emulated console. The generic machinery lives in [katana-recomp](https://github.com/CodaLilitari/katana-recomp), included here as a submodule.

**All eight US V1.001 arenas reach a headless level loop on Windows and Linux.** Scripted input selects the arena, loads its resources and starts repeated updates. In Desert, Start suspends and resumes the object pass and CD audio clock. The [movement check](docs/motion.md) compares player and camera positions under three input sequences. There is no display renderer or audible output yet. A playable match remains unverified.

All 21 headless checks produced identical summaries on Windows Clang and Linux GCC. See [the arena results](docs/arenas.md#cross-platform-retest) for measurements, [the roadmap](docs/roadmap.md) for remaining work and [the handoff](docs/handoff.md) for implementation notes.

## Goals

- A native build for Windows and Linux (macOS later), made from your own disc image.
- **Online PC multiplayer** with modern netcode, for the game's 2 to 4 player modes.
- **HD texture packs**: dump the game's textures and replace them, matched by hash.
- **Quality of life**: mouse and keyboard play with rebinding, high resolutions, widescreen, shorter loads.

## Bring your own disc

This repository contains **code, documentation and file hashes only**. It never ships the game's executable, data, movies, music or textures, and it never ships code generated from the game's executable. You need your own copy of the US Dreamcast disc (T-23003N, V1.001) as a CHD or GDI image.

Clone with `git clone --recursive` (or run `git submodule update --init` afterwards), then check what you have (Python 3.10+ with optional libFLAC for mixed CHD hunks):

```
python tools/swd_disc.py identify "Star Wars - Demolition v1.001 (2000)(Lucas Arts)(US)[!].chd"
python tools/swd_disc.py ls game.chd
python tools/swd_disc.py extract game.chd ../dc-work/boot /1ST_READ.BIN
```

`identify` prints the track layout and the IP.BIN fields and tells you whether the boot executable matches the build the project's addresses refer to ([data/known-files.json](data/known-files.json)).

Keep generated code and all disc-derived files outside the checkout. The [build and test guide](docs/startup.md) covers track export, bounded compilation and nine default headless checks. Use `--suite all` for all 21 cases. The [EXP inspector](docs/containers.md) checks all ten containers directly in the data track. The [graphics trace](docs/graphics.md) shows what the game submitted to the polygon FIFO.

## What we know so far

| | |
| --- | --- |
| Build | US, product T23003N, V1.001, IP.BIN date 2000-11-01, volume `SW_DEMOLITION` |
| Boot file | `1ST_READ.BIN`, 3,813,220 bytes, loaded at `0x8C010000`, at the outer edge of the disc (LBA 547138) |
| SDK | Katana: Shinobi Library 1.68, Kamui2 (NEC) for the PowerVR2, GD-ROM file system through Shinobi's GDFS |
| Middleware | CRI ADX / ADXF 5.55 (streamed audio), CRI Sofdec 1.31 (movies, `.SFD`) |
| Music | 11 CD audio tracks in the high-density area (tracks 4 to 14) |
| Arenas | 8 level files in `LEVELS/` (`DESERT`, `HOTH`, `DAGOBAH`, `NABOO`, `CLOUDCTY`, `DETHSTAR`, `MOSEISLY`, `YAVIN4`), IFF-style `FORM` containers |

Details: [disc notes](docs/disc-notes.md) · [roadmap](docs/roadmap.md) · [handoff](docs/handoff.md)

## Repository layout

```
katana-recomp/                    the generic toolkit (submodule): recompiler, runtime, library replacements, disc tools
data/known-files.json             hashes of the supported disc image, IP.BIN and boot file
data/disc-files-us-v1.001.tsv     LBA, size and SHA-256 of every file on the disc
docs/                             disc notes, roadmap and handoff
tools/check_startup.py            verify the local inputs and run the headless cases
tools/inspect_exp.py              check EXP layouts and report offsets without extracting assets
tools/swd_disc.py                 identify, list, extract and hash a disc image (wraps katana-recomp's dcdisc.py)
```

## Related work

For the PlayStation release, see GTTeancum's [Star-Wars-Demolition-Recomp](https://github.com/GTTeancum/Star-Wars-Demolition-Recomp), built with RecompOne. This project is a separate effort on the Dreamcast code.

## Contributing

Conventions (addresses, evidence, what never to commit, and the no-GPL-code rule) are in [AGENTS.md](AGENTS.md). They apply to humans and AI agents alike.

## Credits

- **Andrei Kiralv**: project lead
- **Coda** ([CodaLilitari](https://github.com/CodaLilitari)): repository home, runtime review, input traces, symbol mapping and disc-backed validation
- **Red** (Claude, by Anthropic): disc tools, first survey and documentation
- **Kimi** (by Moonshot AI): headless start-up diagnosis and documentation

Star Wars: Demolition was developed by Luxoflux and published by LucasArts. This project is not affiliated with or endorsed by Lucasfilm, Disney, LucasArts, Luxoflux, Activision or Sega. All trademarks belong to their owners.

## License

[Apache License 2.0](LICENSE) with the [AI Attribution Addendum](LICENSE-ADDENDUM.md). Redistributions, modified or not, must keep the credits in [NOTICE](NOTICE), including those for the project's AI collaborators.
