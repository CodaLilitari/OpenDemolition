# OpenDemolition

OpenDemolition is a native PC port of **Star Wars: Demolition** for the Sega Dreamcast (2000). You build it locally from your own US V1.001 disc. [Katana](https://github.com/CodaLilitari/katana-recomp) translates the game's SH-4 code into C ahead of time and provides the runtime.

**A port, not an emulator.** The plan is to replace Sega's and CRI's libraries with native code at the [functions the game calls](docs/library-boundary.md). Today's build is the baseline for that work: it still runs those libraries, recompiled, over models of the console's devices.

**Can I play it yet?** You can start it. Since 14 December 2026 the game [runs in a window](docs/play.md) from your own disc: the logo movies, the title screen, the menus and all eight arenas at 60 frames per second, with [keyboard, mouse and gamepad](docs/controls.md) controls laid out for this game. **It has effects, movie sound and, once you have exported the disc's audio tracks, [music](docs/sound.md#the-music). Nobody has heard it on a real sound device yet, and it cannot save.** It runs on Linux and on Windows (checked on an NVIDIA GPU), and nobody has played a whole match yet. Scripted controller input can select [all eight arenas](docs/arenas.md#cross-platform-retest), start the level loop, and pause and resume updates in Desert. Windows Clang 20, Linux GCC 15 and Linux Clang 21 produced identical summaries for [all 21 checks](docs/startup.md#fresh-clone-results).

[Play it](docs/play.md) · [Library boundary](docs/library-boundary.md) · [Sound](docs/sound.md) · [Files](docs/files.md) · [Build and test](docs/startup.md) · [Preview frames](docs/preview.md) · [Input response](docs/motion.md#when-the-images-change) · [Arena results](docs/arenas.md) · [Graphics investigation](docs/graphics.md) · [Texture checks](docs/graphics.md#three-reads-per-submitted-reference) · [Roadmap](docs/roadmap.md) · [Developer handoff](docs/handoff.md)

## What the build does today

The [offline viewer](docs/preview.md#compare-captures-locally) compares 640 × 480 captures with a wipe slider and counts pixels that differ. All eight arena cases produced distinct, nonblack frames. The [21 reference checks](docs/preview.md#measurements) include one black selection transition. You can also try [Katana's original demo scene](https://github.com/CodaLilitari/katana-recomp/blob/4778a50ec1a8f1362c9b955c0e843dc59f54696b/docs/preview.md#try-it-without-a-disc) without a disc.

![Headless Desert test. After 792 samples the Up run was 59.81 game units from the coasting vehicle and the Up plus Right run was 14.07 units away.](docs/images/desert-motion.png)

*Three runs start with the same inputs. In one, the vehicle coasts. In the others, the script holds Up or Up + Right for 350 virtual frames. The graph shows how far each vehicle is from the coasting vehicle at each sample. See the [vehicle and camera measurements](docs/motion.md#reading-the-graph) and the [eight-arena report](docs/arenas.md#cross-platform-retest).*

## Goals

- A native build for Windows and Linux (macOS later), made from your own disc image.
- **Online PC multiplayer** with modern netcode, for the game's 2 to 4 player modes.
- **HD texture packs**: dump the game's textures and replace them, matched by hash.
- **Quality of life**: mouse and keyboard play with rebinding ([in, and untried by hand](docs/controls.md)), high resolutions, widescreen, shorter loads.

## Bring your own disc

Use a CHD or GDI image of the US Dreamcast release (T-23003N, V1.001). The repository excludes the retail executable, game assets and generated C. Keep your image and all generated files outside the checkout.

Clone the project and its toolkit from either host. The relative [submodule URL](.gitmodules) keeps both downloads on the host you choose.

From [GitHub](https://github.com/CodaLilitari/OpenDemolition)

```sh
git clone --recurse-submodules https://github.com/CodaLilitari/OpenDemolition.git
```

From [GitLab](https://gitlab.com/codalilitari/opendemolition)

```sh
git clone --recurse-submodules https://gitlab.com/codalilitari/opendemolition.git OpenDemolition
```

Run one clone command, then enter `OpenDemolition`. If your existing checkout still points to the original repository name, update it from that checkout with `git remote set-url origin https://github.com/CodaLilitari/OpenDemolition.git`. After pulling, run `git submodule sync` and `git submodule update --init`. Forks without a sibling toolkit can set `git config submodule.katana-recomp.url https://github.com/CodaLilitari/katana-recomp.git` before the update.

With Python 3.10 or newer, check the image and list its files. Substitute your own image path.

```sh
python -B tools/swd_disc.py identify ../dc-work/game.chd
python -B tools/swd_disc.py ls ../dc-work/game.chd
```

`identify` compares the boot executable with [the known build](data/known-files.json). Follow the [build guide](docs/startup.md) for extraction, strict track export, compilation and the nine default checks. Mixed CHD hunks require [libFLAC](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/chd.md). Use `--suite all --queues --texture-probes` for [an exact comparison with all 21 reference summaries](docs/startup.md#compare-a-full-report).

To explore the disc layout without running a build, see the [EXP inspector](docs/containers.md) and [disc notes](docs/disc-notes.md).

## What we know so far

| | |
| --- | --- |
| Build | US, product T23003N, V1.001, IP.BIN date 2000-11-01, volume `SW_DEMOLITION` |
| Boot file | `1ST_READ.BIN`, 3,813,220 bytes, loaded at `0x8C010000`, at the outer edge of the disc (LBA 547138) |
| SDK | Katana: Shinobi Library 1.68, Kamui2 (NEC) for the PowerVR2, GD-ROM file system through Shinobi's GDFS |
| Middleware | CRI ADX / ADXF 5.55 (streamed audio), CRI Sofdec 1.31 (movies, `.SFD`) |
| Music | 11 CD audio tracks in the high-density area (tracks 4 to 14) |
| Arenas | 8 level files in `LEVELS/` (`DESERT`, `HOTH`, `DAGOBAH`, `NABOO`, `CLOUDCTY`, `DETHSTAR`, `MOSEISLY`, `YAVIN4`), IFF-style `FORM` containers |

## Repository layout

```
katana-recomp/                    the generic toolkit (submodule): recompiler, runtime, library replacements, disc tools
data/known-files.json             hashes of the supported disc image, IP.BIN and boot file
data/disc-files-us-v1.001.tsv     LBA, size and SHA-256 of every file on the disc
docs/                             disc notes, headless measurements, roadmap and handoff
tools/check_startup.py            verify the local inputs and run the headless cases
tools/check_play.py               compare frames drawn on the GPU by the play build with the CPU preview
tools/inspect_exp.py              check EXP layouts and report offsets without extracting assets
tools/swd_disc.py                 identify, list, extract and hash a disc image (wraps katana-recomp's dcdisc.py)
```

## Related work

For the PlayStation release, see GTTeancum's [Star-Wars-Demolition-Recomp](https://github.com/GTTeancum/Star-Wars-Demolition-Recomp), built with RecompOne. This project is a separate effort on the Dreamcast code.

## Contributing

Conventions (addresses, evidence, what never to commit, and the no-GPL-code rule) are in [AGENTS.md](AGENTS.md). They apply to humans and AI agents alike.

## Credits

- **Andrei Kiralv**: project lead
- **Coda** ([CodaLilitari](https://github.com/CodaLilitari)): repository home, runtime review, input traces, symbol mapping, disc-backed validation and the offline frame viewer
- **Red** (Claude, by Anthropic): disc tools, first survey, the first playable build and its GPU checks, documentation
- **Kimi** (by Moonshot AI): headless start-up diagnosis and documentation

Star Wars: Demolition was developed by Luxoflux and published by LucasArts. This project is not affiliated with or endorsed by Lucasfilm, Disney, LucasArts, Luxoflux, Activision or Sega. All trademarks belong to their owners.

## License

[Apache License 2.0](LICENSE) with the [AI Attribution Addendum](LICENSE-ADDENDUM.md). Redistributions, modified or not, must keep the credits in [NOTICE](NOTICE), including those for the project's AI collaborators.
