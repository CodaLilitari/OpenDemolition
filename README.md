# OpenDemolition

**[Play online with a friend](#play-online)** · [Español](docs/README.es.md) · [Português do Brasil](docs/README.pt-BR.md) · [Français](docs/README.fr.md)

OpenDemolition brings **Star Wars: Demolition** (Dreamcast, 2000) to PC. The graphical launcher builds the player on your computer using your own **US V1.001** disc image.

## Start playing

**In this source branch**, open **Setup → Enhancements** to choose a texture pack, anti-aliasing, final-picture filtering, [HD cinematics](docs/play.md#hd-cinematics), 48 kHz audio, smoother pan and level changes, or CHD preloading. [Settings and capture guide](docs/play.md#optional-enhancements) · [How the audio works](docs/sound.md#optional-hd-audio). The released v0.4.0 player predates these controls. Keep the game and any texture packs local.

**[Download OpenDemolition v0.4.0](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.4.0/OpenDemolition-v0.4.0-source.zip)** | [Latest release](https://github.com/CodaLilitari/OpenDemolition/releases/latest) | [Illustrated setup guide](docs/play.md#one-time-setup)

1. Extract the complete **OpenDemolition-v0.4.0-source.zip**. It includes Katana, the toolkit the launcher uses. GitHub's automatic source archives omit the toolkit.
2. Install [Python with Tk, a C compiler and SDL3 development files](docs/play.md#what-you-need). The launcher handles disc extraction, verification and compilation.
3. On **Windows**, double-click **OpenDemolition.pyw** in the extracted folder. On **Linux**, run `python3 OpenDemolition.pyw` there.
4. Select your `.chd` or `.gdi` file. If setup asks for SDL3, open [**Build settings**](docs/play.md#build-settings), select the unpacked development folder and choose **Done**. Pick your display settings and choose **Set up & play**.
5. For offline play, choose **Yes** when the game asks to create a [VMU save](docs/saves.md#saving-now). Keep the image available for future launches.

[![OpenDemolition v0.2.0 one-time setup on Windows with the disc picker, Build settings and Set up & play](docs/screenshots/setup.png)](docs/play.md#one-time-setup)

**Next time**, open **OpenDemolition.pyw** to play. Use [**Setup.pyw**](docs/play.md#reopen-setup) to change display settings, locate a moved disc or check for updates. Automatic checks start off.

**Did v0.3.0's setup fail on Linux?** v0.3.0 did not build with GCC. Extract the ZIP above and run setup from the new folder.

**Already on v0.2.0 or v0.3.x?** Save and quit the game. In **Setup.pyw**, choose **Check now → Install & play** to build v0.4.0 and carry over your settings and VMU saves. For a [manual upgrade](docs/play.md#updates), choose a new, empty **Player folder**. Reusing the old folder starts the old player.

**Coming from v0.1.0?** Download the complete ZIP above and extract it into a fresh folder. The older release predates the graphical launcher. Keep your old player and saves. See [updates and save locations](docs/play.md#updates).

[Controls](docs/controls.md) | [Local multiplayer](docs/controls.md#two-players) | [Offline controls and MCP](docs/agent.md)

## Play online

Select **Online** on the main menu, just below **Multi Player Games**. Each player needs their own US V1.001 disc image. Use the same version of OpenDemolition if you can. v0.4.0 also plays v0.3.0 and v0.3.1. You can set up the whole match in the game. The [terminal commands](#optional-command-line-play) also work.

| Main menu | Online |
| --- | --- |
| ![Online selected between Multi Player Games and Tournament Chart](docs/screenshots/online-main.png) | ![Online submenu with Host Game, Join Game and Back](docs/screenshots/online-menu.png) |

1. **Player 1** shares their IPv4 address privately. On the same network, use the host's local IPv4 address. On Windows, `ipconfig` lists it under the active adapter. For different networks, see [connecting over the internet](docs/online.md#connecting-over-the-internet).
2. **Player 1** selects **Online → Host Game**. Keep the settings as they are, then select **Host Game** to wait for Player 2.
3. **Player 2** selects **Online → Join Game**. Type the host's IPv4 address in **Host IP**. Enter the port separately. On a controller, press A to edit digits, move left or right, change digits with up or down and press A to accept. Choose **Join Game**.
4. The game restarts to connect. Player 1 chooses **Yes** to continue without saving, then **2 PLAYER GAMES → Battle Versus**. Each player picks a driver. Both PCs show the same split screen.

**Rollback** is on for both players to begin with. The game goes on without waiting for the other PC and corrects itself when the other player did something it had not expected. If the picture hesitates when you play somebody far away, the host can raise **Input Delay** to 3 or 4.

**Three or four players** will be able to play online in the next release. The host then chooses how many in **Host Game** ([more](docs/online.md#in-game-online-menu)).

[Host and join screens](docs/online.md#in-game-online-menu) · [Connection help](docs/online.md#connection-help) · [Controls](docs/controls.md)

### Optional command-line play

To start from a terminal instead, run the commands below in the installed player's folder. Skip these steps if you started from **Online**.

1. **Both players** finish [one-time setup](docs/play.md#one-time-setup) with the same release and game settings, then close the game. Open `Setup.pyw` (`python3 Setup.pyw` on Linux) to find [**Player folder**](docs/screenshots/setup-player.png). Open that folder in your file manager. On Windows, type `powershell` in the address bar and press Enter. On Linux, open a terminal there.
2. **Player 1** shares their address privately. On the same Wi-Fi or wired network, use the host's local IPv4 address. Find it in network settings or run `ipconfig` on Windows and look under the active adapter. For different networks, see [connecting over the internet](docs/online.md#connecting-over-the-internet).
3. **Player 1 runs the host command first** and waits. **Player 2 runs the join command** on their own computer. Replace `192.168.1.23` with Player 1's address and keep `:7845`.

| System | Player 1 hosts | Player 2 joins |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 2 --rollback 8` | `.\OpenDemolition.exe --join 192.168.1.23:7845 --rollback 8` |
| Linux | `./OpenDemolition --host 7845 --input-delay 2 --rollback 8` | `./OpenDemolition --join 192.168.1.23:7845 --rollback 8` |

**Once connected**, Player 1 chooses **Yes** to continue **without saving** (Left, then `J` or gamepad A). Choose **2 PLAYER GAMES → Battle Versus**, an arena and a driver. Player 2 picks their driver. Player 1 drives on the left, Player 2 on the right. Online play assigns the second controller automatically.

[See the split screen](docs/screenshots/online-windows.jpg) · [Connection help](docs/online.md#connection-help) · [Controls](docs/controls.md)

Scripts have played whole matches from these menus between two windows on one PC, on [Linux and on Windows](docs/online.md#what-has-been-tested), over simulated lines of up to 130 ms each way. A match between two PCs still needs somebody to play it.

## Project status

**A port, not an emulator — and not merely a recompilation.** Recompilation is the scaffolding, not the destination. The plan is to replace Sega's and CRI's libraries with native code at the [functions the game calls](docs/library-boundary.md), and then, function by function and subsystem by subsystem, to replace Luxoflux's recompiled game code itself with readable native source, verified against the recompiled build as the reference. The end state is a true port: no generated recompiled code and no console device models in the shipping build, only native code reading data from your own disc. The second part of that is done in the source here: all of the game's own code is [written by hand in C](docs/port.md). On this branch, `native`, [the libraries are C as well](docs/libraries.md), all 179 routines of them that the game calls. Whole runs are being compared with the original. No player is built with them yet: to play, take a release or the branch `main`. The [roadmap](docs/roadmap.md#end-state-a-true-port) orders the way there.

**What can I play?** The current build supports menus, all eight arenas, sound, [keyboard, mouse and gamepad input](docs/controls.md) and [two-player split screen](docs/controls.md#two-players). Claude tested an earlier Windows build from the intro to a battle. The [offline test driver](docs/agent.md#verified-behavior) has since reached all eight arenas on Windows. A complete match remains unverified.

| [![Choosing an arena](docs/screenshots/select-arena.jpg)](docs/screenshots/select-arena.jpg) | [![Choosing a driver and vehicle](docs/screenshots/choose-contestant.jpg)](docs/screenshots/choose-contestant.jpg) |
| --- | --- |
| [![Tatooine, with Boba Fett targeted](docs/screenshots/tatooine.jpg)](docs/screenshots/tatooine.jpg) | [![Hoth](docs/screenshots/hoth.jpg)](docs/screenshots/hoth.jpg) |
| [![The Death Star, a TIE fighter overhead](docs/screenshots/death-star.jpg)](docs/screenshots/death-star.jpg) | [![Naboo](docs/screenshots/naboo.jpg)](docs/screenshots/naboo.jpg) |
| [![Yavin 4](docs/screenshots/yavin4.jpg)](docs/screenshots/yavin4.jpg) | [![Cloud City](docs/screenshots/cloud-city.jpg)](docs/screenshots/cloud-city.jpg) |
| [![Two players on Tatooine in a split screen](docs/screenshots/two-players.jpg)](docs/screenshots/two-players.jpg) | [![Four players on Hoth](docs/screenshots/four-players.jpg)](docs/screenshots/four-players.jpg) |

*Frames drawn by the play build: choosing an arena and a vehicle, then six of the eight arenas in the first ten seconds of a battle, driving, steering and firing under a controller script, two players on Tatooine, player two flying while player one waits, and four players on Hoth. Linux, OpenGL on Mesa's software renderer, at the console's own 640 × 480. [How they were made](docs/screenshots/README.md).*

[Play it](docs/play.md) · [Controls](docs/controls.md) · [Library boundary](docs/library-boundary.md) · [Sound](docs/sound.md) · [Files](docs/files.md) · [Saves](docs/saves.md) · [Build and test](docs/startup.md) · [Preview frames](docs/preview.md) · [Input response](docs/motion.md#when-the-images-change) · [Arena results](docs/arenas.md) · [Graphics investigation](docs/graphics.md) · [Roadmap](docs/roadmap.md) · [Developer handoff](docs/handoff.md)

## What the build does today

- **The game plays in a window.** Katana's front end draws every frame on the GPU (OpenGL 3.3) at a target of 60 frames per second. The setup window offers 1× to 4× the console's 640 × 480 resolution. In the 16 cases compared, 98.7% to 100% of its pixels are within 8/255 of the CPU preview ([play.md](docs/play.md#what-has-been-checked)).
- **Sound.** Effects, movie soundtracks, voices and the disc's music are mixed natively and played through SDL3 ([sound.md](docs/sound.md)). Nobody has heard it on a real sound device yet.
- **Controls.** A keyboard and mouse layout made for this game, any gamepad, rebinding by file. The game always acts on the [newest reading](docs/controls.md#the-game-acts-on-old-readings); its own reader could be four frames behind. Typed keys and mouse movement reach the game exactly as a controller script does ([controls.md](docs/controls.md)).
- **The game's own code is C.** All 1,114 routines that the game uses, 437 KB of them, have been written by hand in place of the recompiled ones: the way from the logos through the menus into a match and back, loading an arena, the ground and the sky, the vehicles with their specials, the weapons, the computer's drivers, and everything in the eight arenas. More than 80 million calls came out as the original's do, and so did every frame of 101 runs ([port.md](docs/port.md)). What is still recompiled are the console's own libraries. This is in the source here and will be in the next release.
- **The first library replaced.** Katana's native file library answers all 436,461,846 calls of the 21 test runs exactly as the game's own does ([files.md](docs/files.md)). It is built on request, not yet by default.
- **Checked from power-on.** 21 scripted runs, from the logo movies into all eight arenas with pause and resume, are pinned as reference summaries ([startup.md](docs/startup.md)), along with the car's measured [response to input](docs/motion.md#when-the-images-change). Windows Clang, Linux GCC and Linux Clang agreed on them before the sound work changed 20 of them on 14 December; the current ones come from Linux and wait for a Windows run.
- **Saves.** Setup configures the [memory unit](docs/saves.md) in the player folder. The game creates its save on that unit and loads it at the next start. Either the game's own save library over Katana's model of the unit, or [Katana's native one](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/backup.md) in a build with `native/backup-us-v1.001.csv`: the same unit, byte for byte.
- **Texture packs.** `--dump-textures` writes the game's textures as PNG images; `--textures` draws your own, at any size, in their place ([play.md](docs/play.md#texture-packs)). `tools/dump_textures.py` dumps every arena from scripts, and Katana's upscale tool makes a pack from that with an image model: a first one, all 1,532 textures four times the size, exists on Andrei's PC. Packs are the game's art and never go in this repository.
- **Save states, the first step to online play.** F5 saves the whole machine and F9 loads it back, at any moment of play. A run rewound, or loaded in a new process, goes on exactly as it went, frame for frame, and taking states changes nothing. The same build on Linux and Windows runs the game the same at every frame, to the last byte of the machine's state ([state.md](docs/state.md)).
- **Online play with rollback.** The [Online menu](#play-online) connects two players directly. Both PCs run the full game and exchange controller inputs. A PC guesses the other player's until they arrive, and when a guess was wrong it goes back and plays those frames again, unseen. In [tests](docs/online.md#what-has-been-tested) on one PC with simulated lines, both players' games stayed the same at every frame.
- **Three and four players**, in the source here and the next release: on [one screen](docs/controls.md#three-and-four-players), with a controller for each, or [online](docs/online.md#in-game-online-menu). Earlier versions never found the fourth controller and drew half of each picture. Scripts have played such matches, people have not yet.
- **Not yet:** a match between two PCs, widescreen. The [roadmap](docs/roadmap.md) has the order.

## Goals

- A native build for Windows and Linux (macOS later), made from your own disc image.
- **Online PC multiplayer** with modern netcode, for the game's 2 to 4 player modes.
- **HD texture packs** work by decoded texture hash. [Prepare a local pack](docs/play.md#texture-packs) and select its folder in Setup.
- **Quality of life**: mouse and keyboard play with rebinding ([in, and untried by hand](docs/controls.md)), high resolutions, widescreen, shorter loads.

## Bring your own disc

Use a CHD or GDI image of the US Dreamcast release (T-23003N, V1.001). The repository excludes the retail executable, game assets and generated C. Keep your image and all generated files outside the checkout.

For [graphical setup](docs/play.md#one-time-setup), the complete release ZIP above is enough. Developers can clone the project and its toolkit from either host. The relative [submodule URL](.gitmodules) keeps both downloads on the host you choose.

From [GitHub](https://github.com/CodaLilitari/OpenDemolition)

```sh
git clone --recurse-submodules https://github.com/CodaLilitari/OpenDemolition.git
```

From [GitLab](https://gitlab.com/codalilitari/opendemolition)

```sh
git clone --recurse-submodules https://gitlab.com/codalilitari/opendemolition.git OpenDemolition
```

Run one clone command, then enter `OpenDemolition`. If your existing checkout still points to the original repository name, update it from that checkout with `git remote set-url origin https://github.com/CodaLilitari/OpenDemolition.git`. After pulling, run `git submodule sync` and `git submodule update --init`. Forks without a sibling toolkit can set `git config submodule.katana-recomp.url https://github.com/CodaLilitari/katana-recomp.git` before the update.

Open `OpenDemolition.pyw` for [one-time setup](docs/play.md#one-time-setup). The following developer checks are optional. To identify the image and list its files, substitute your own image path.

```sh
python -B tools/swd_disc.py identify ../dc-work/game.chd
python -B tools/swd_disc.py ls ../dc-work/game.chd
```

`identify` compares the boot executable with [the known build](data/known-files.json). Follow the [build guide](docs/startup.md) for extraction, strict track export, compilation and the nine default checks. Mixed CHD hunks require [libFLAC](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/chd.md). Use `--suite all --queues --texture-probes` for [an exact comparison with all 21 reference summaries](docs/startup.md#compare-a-full-report).

To explore the disc layout without running a build, see the [EXP inspector](docs/containers.md) and [disc notes](docs/disc-notes.md).

**Playing from the image.** Since 15 December the play build reads the CHD or GDI itself: `kr_play game.chd`, or start it with nothing and it finds the image or asks for it ([play.md](docs/play.md#from-the-image)). It plays only an image whose `1ST_READ.BIN` is the one the build was made from. The launcher extracts and checks the boot file during setup. The resulting player contains translated game code and must stay on your computer.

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
tools/screenshots.py              make the README's screenshots from your own play build
port/                             the game's own code, written by hand in C
tools/swd_port.py                 compare that code with the recompiled game, call by call and frame by frame
native/                           Demolition's own native code: file-library glue, the random seed, the controller read
play/controls.txt                 the keyboard, mouse and gamepad layout for the play build
docs/screenshots/                 the README's screenshots, and how they were made
```

## Related work

For the PlayStation release, see GTTeancum's [Star-Wars-Demolition-Recomp](https://github.com/GTTeancum/Star-Wars-Demolition-Recomp), built with RecompOne. This project is a separate effort on the Dreamcast code.

## Contributing

Conventions (addresses, evidence, what never to commit, and the no-GPL-code rule) are in [AGENTS.md](AGENTS.md). They apply to humans and AI agents alike.

## Credits

- **Andrei Kiralv**: project lead
- **Coda** ([CodaLilitari](https://github.com/CodaLilitari)): repository home, runtime review, input traces, symbol mapping, disc-backed validation, the offline frame viewer, the first Windows run on a graphics card, sound listening and captures, the setup launcher, in-game Online menu, optional updates and offline agent tools
- **Red** (Claude, by Anthropic): disc tools, first survey, the first playable build and its GPU checks, the sound mixer, the native file library, the controls, documentation
- **Kimi** (by Moonshot AI): headless start-up diagnosis and documentation
- **Nua** (Muse, by Meta): roadmap and README direction — the true-port end state

Star Wars: Demolition was developed by Luxoflux and published by LucasArts. This project is not affiliated with or endorsed by Lucasfilm, Disney, LucasArts, Luxoflux, Activision or Sega. All trademarks belong to their owners. The screenshots show their game running in this port; the game's art in them is theirs, not covered by this project's licence.

## License

[Apache License 2.0](LICENSE) with the [AI Attribution Addendum](LICENSE-ADDENDUM.md). Redistributions, modified or not, must keep the credits in [NOTICE](NOTICE), including those for the project's AI collaborators.
