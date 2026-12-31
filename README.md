# OpenDemolition — Native C port

**Star Wars: Demolition** · Dreamcast (2000) · Windows, Linux and macOS · [Android preview](#android-preview)

OpenDemolition is an unofficial source port. **[The native C player](docs/native.md) is the default.** It runs the game and its libraries in C. You supply a US V1.001 Dreamcast disc image for the game data.

Play with the original graphics and sound or turn on [HD enhancements](docs/play.md#optional-enhancements).

[Online play (desktop)](#play-online) · [Controls](docs/controls.md) · [How the native port works](docs/native.md#what-runs) · [Español](docs/README.es.md) · [Português do Brasil](docs/README.pt-BR.md) · [Français](docs/README.fr.md)

## Start playing

| Your system | Download v0.7.0 |
| --- | --- |
| **Windows** 10 or 11, 64-bit | **[OpenDemolition-v0.7.0-windows-x64.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-windows-x64.zip)** |
| **Linux**, 64-bit, from 2022 on (Ubuntu 22.04 or newer) | **[OpenDemolition-v0.7.0-linux-x64.tar.gz](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-linux-x64.tar.gz)** |
| **macOS** 11 or later, Apple chip or Intel | **[OpenDemolition-v0.7.0-macos-universal.tar.gz](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-macos-universal.tar.gz)**, not played by anybody yet |

You need your own **US V1.001** Dreamcast disc as a `.chd` or `.gdi` image, and nothing else: no Python, no compiler. [SHA-256](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/SHA256SUMS.txt) · [Latest stable release](https://github.com/CodaLilitari/OpenDemolition/releases/latest)

1. **Unpack** the whole download into a folder of your own, in Documents for example. The game keeps its saves there.
2. Open **OpenDemolition**. Windows and macOS do not know the program and [ask first](docs/play.md#if-your-system-does-not-know-the-program).
3. **Browse** to your disc image, or drop it onto the window. It is checked at once and stays where it is.
4. Choose **Play**. When the game asks to create a [VMU save](docs/saves.md#saving-now), choose **Yes**.

[![OpenDemolition's start window with the disc image, the picture, the enhancements, the two games and Play](docs/screenshots/start.png)](docs/play.md#the-start-window)

**Next time**, OpenDemolition starts the game right away. Open **OpenDemolition-Setup** to change the picture, the sound or the disc.

### New in v0.7.0

- **[Your own view online](docs/online.md#your-own-view).** Whoever plays online has the whole screen for their own view and hears what is around them. F8 shows the views of all. Players who share a computer keep the split screen.
- **[Your own controls](docs/controls.md#changing-them).** The start window has a page for them: click a field and press the key, the mouse button or the gamepad button that you want there, also while the game runs.
- **[The menus with a mouse](docs/controls.md#the-menus).** Point and click everywhere in the game. The right button goes back, and names can be typed. Esc pauses a match and goes back in the menus, instead of quitting.
- **[Faster than the console](docs/play.md#faster-than-the-console).** 60 pictures a second with three or four players too, where the console had 30, and three seconds from the menus to an arena instead of nine or more.

[![One match on four computers: what each of the four players sees](docs/screenshots/online-own-views.jpg)](docs/online.md#your-own-view)

See the [release notes](docs/releases/v0.7.0.md). v0.7.0 plays online with v0.7.0 only.

### Updating from an earlier version

- **You have a download from v0.5.1 on.** Unpack the new one over the old folder. Your saves, controls and settings stay, since they are not in the download.
- **You have a player that was built on your computer** (v0.5.0 and earlier). Save in the game and quit. The download [offers to copy your saves](docs/play.md#from-a-version-that-was-built-on-your-computer) when you choose **Play** for the first time. Or stay with that way of playing: **Setup.pyw → Check now → Install & play** still builds the newest version and carries everything over.

Moments kept with F5 belong to the version that made them.

### Build it yourself

**[OpenDemolition-v0.7.0-source.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-source.zip)** has the source, the pinned Katana toolkit and a setup window that builds the player on your computer, with [Python, a C compiler and SDL3](docs/play.md#build-it-yourself). GitHub's automatic source archives lack Katana.

### Android preview

**[Download the Android preview APK (ARM64)](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0-android-preview.1/OpenDemolition-android-arm64-debug.apk)** · [Setup and release notes](https://github.com/CodaLilitari/OpenDemolition/releases/tag/v0.5.0-android-preview.1) · [SHA-256](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0-android-preview.1/SHA256SUMS.txt)

This offline test build needs **Android 9 or later**, a **64-bit Arm** phone or tablet with **OpenGL ES 3.0**, and your own **US V1.001 Dreamcast CHD** stored on the device. The APK is debug-signed. Testing on physical devices is still open.

Install the APK, leave enhancements off and tap **Run startup check**. Select your CHD and look for **413 of 413 scenes drawn** with zero dropped or unsupported scenes. Then tap **Play** and try the touch controls or a gamepad. See the [device checklist](https://github.com/CodaLilitari/OpenDemolition/blob/v0.5.0-android-preview.1/docs/android.md#device-checklist).

[Controls](docs/controls.md) | [Local multiplayer](docs/controls.md#two-players) | [Offline controls and MCP](docs/agent.md)

## Play online

Select **Online** on the main menu below **Multi Player Games**. Each player needs their own US V1.001 disc image, and everybody the same version and [the same of its two games](docs/play.md#the-recompiled-game). Others are refused before a match starts. Older releases had different compatibility rules. The [terminal commands](#optional-command-line-play) also work.

| Main menu | Online |
| --- | --- |
| ![Online selected between Multi Player Games and Tournament Chart](docs/screenshots/online-main.png) | ![Online submenu with Host Game, Join Game and Back](docs/screenshots/online-menu.png) |
| **Until everybody is there** | **For friends who are somewhere else** |
| ![Waiting for player 2, with the address for friends on the same network and a button to ask the router](docs/screenshots/online-waiting.png) | ![The router lets them in while you play. The address is hidden, with buttons to copy and to show it](docs/screenshots/online-open.png) |

1. **Player 1** selects **Online → Host Game**. Keep the settings as they are, then select **Host Game** again. The game restarts and shows [the address for the others](docs/online.md#until-everybody-is-there) until they have come.
2. **Player 1** gives it to Player 2, privately. On the same network it is the upper one. For a friend somewhere else choose **Ask the router**, which lets them in while you play, then **Copy the address**, and send that. [If the router does not do it](docs/online.md#connecting-over-the-internet), there are other ways.
3. **Player 2** selects **Online → Join Game**, pastes the address with Ctrl+V or types it, and selects **Join Game**. On a controller, press A to edit digits, move left or right, change digits with up or down and press A to accept.
4. Once both are there, Player 1 chooses **Yes** to continue without saving, then **2 PLAYER GAMES → Battle Versus**. Each player picks a driver, and has [the whole screen](docs/online.md#your-own-view) for their own view.

**Rollback** is on for both players to begin with. The game goes on without waiting for the other PC and corrects itself when the other player did something it had not expected. If the picture hesitates when you play somebody far away, the host can raise **Input Delay** to 3 or 4.

**Three or four players** can join the same match. Choose **PLAYERS** in **Host Game** and set the count before starting. Once everyone connects, choose **MULTI PLAYER GAMES**. See [the host screen and a four-player match](docs/online.md#in-game-online-menu).

[Host and join screens](docs/online.md#in-game-online-menu) · [Connection help](docs/online.md#connection-help) · [Controls](docs/controls.md)

### Optional command-line play

To start from a terminal instead, run the commands below in the installed player's folder. Skip these steps if you started from **Online**.

1. **Both players** have started the same release once, with the same game settings, and closed it. Open the folder of the game: **OpenDemolition-Setup → Game folder**, or the [**Player folder**](docs/screenshots/setup-player.png) of `Setup.pyw` if you built it yourself. On Windows, type `powershell` in the address bar and press Enter. On Linux and macOS, open a terminal there.
2. **Player 1** shares their address privately. On the same Wi-Fi or wired network, use the host's local IPv4 address. Find it in network settings or run `ipconfig` on Windows and look under the active adapter. For different networks, add `--open-port` to the host's command and see [connecting over the internet](docs/online.md#connecting-over-the-internet).
3. **Player 1 runs the host command first** and waits. **Player 2 runs the join command** on their own computer. Replace `192.168.1.23` with Player 1's address and keep `:7845`.

| System | Player 1 hosts | Player 2 joins |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 2 --rollback 8` | `.\OpenDemolition.exe --join 192.168.1.23:7845 --rollback 8` |
| Linux, macOS | `./OpenDemolition --host 7845 --input-delay 2 --rollback 8` | `./OpenDemolition --join 192.168.1.23:7845 --rollback 8` |

**Once connected**, Player 1 chooses **Yes** to continue **without saving** (Left, then `J` or gamepad A). Choose **2 PLAYER GAMES → Battle Versus**, an arena and a driver. Player 2 picks their driver. Online play assigns the second controller automatically.

[Connection help](docs/online.md#connection-help) · [Controls](docs/controls.md)

[Windows tests](docs/native.md#verification) ran two, three and four native players on one PC. Earlier [network tests](docs/online.md#what-has-been-tested) included simulated delay. A match across separate PCs still needs verification.

## Project status

The [native build](docs/native.md) links the [game](port/), [library replacements](docs/libraries.md) and Katana’s native services. All **1,114 reachable game routines** and **179 game-facing library entries** have C implementations. The [verified Windows build](docs/native.md#verification) of the native player contains zero translated game functions. It reads constants, tables and other data from the original executable on your disc and never executes its instructions.

**What can I play?** The desktop player supports menus, all eight arenas, sound, [keyboard, mouse and gamepad input](docs/controls.md), split screen and [online play](docs/online.md). The [native test record](docs/native.md#verification) distinguishes scripted runs from manual play.

| [![Choosing an arena](docs/screenshots/select-arena.jpg)](docs/screenshots/select-arena.jpg) | [![Choosing a driver and vehicle](docs/screenshots/choose-contestant.jpg)](docs/screenshots/choose-contestant.jpg) |
| --- | --- |
| [![Tatooine, with the Swoop targeted](docs/screenshots/tatooine.jpg)](docs/screenshots/tatooine.jpg) | [![Hoth](docs/screenshots/hoth.jpg)](docs/screenshots/hoth.jpg) |
| [![The Death Star, a TIE fighter overhead](docs/screenshots/death-star.jpg)](docs/screenshots/death-star.jpg) | [![Naboo](docs/screenshots/naboo.jpg)](docs/screenshots/naboo.jpg) |
| [![Yavin 4](docs/screenshots/yavin4.jpg)](docs/screenshots/yavin4.jpg) | [![Cloud City](docs/screenshots/cloud-city.jpg)](docs/screenshots/cloud-city.jpg) |
| [![Two players on Tatooine in a split screen](docs/screenshots/two-players.jpg)](docs/screenshots/two-players.jpg) | [![Four players on Hoth](docs/screenshots/four-players.jpg)](docs/screenshots/four-players.jpg) |

*Frames drawn by the play build: choosing an arena and a vehicle, then six of the eight arenas in the first ten seconds of a battle, driving, steering and firing under a controller script, two players on Tatooine, player two flying while player one waits, and four players on Hoth. Linux, OpenGL on Mesa's software renderer, at the console's own 640 × 480. [How they were made](docs/screenshots/README.md).*

[Play it](docs/play.md) · [Controls](docs/controls.md) · [Library boundary](docs/library-boundary.md) · [Sound](docs/sound.md) · [Files](docs/files.md) · [Saves](docs/saves.md) · [Build and test](docs/startup.md) · [Preview frames](docs/preview.md) · [Input response](docs/motion.md#when-the-images-change) · [Arena results](docs/arenas.md) · [Graphics investigation](docs/graphics.md) · [Roadmap](docs/roadmap.md) · [Developer handoff](docs/handoff.md)

## What the build does today

- **The game plays in a window.** Katana's front end draws every frame on the GPU (OpenGL 3.3) at a target of 60 frames per second. The start window offers 1× to 4× the console's 640 × 480 resolution. In the 16 cases compared, 98.7% to 100% of its pixels are within 8/255 of the CPU preview ([play.md](docs/play.md#what-has-been-checked)).
- **Widescreen.** You see [more of the arena](docs/play.md#widescreen) at both sides of a wide window or screen, with one to four players. Nothing is stretched, and online each player chooses their own.
- **The original, too.** The start window also offers the [recompiled game](docs/play.md#the-recompiled-game): the program on your own disc, translated for your computer as it starts. Nothing of it is in the download.
- **Sound.** The [mixer](docs/sound.md) combines effects, voices, film soundtracks and music from your own disc. Choose the original 44.1 kHz mix or the [optional 48 kHz mode](docs/sound.md#optional-hd-audio).
- **Controls.** A keyboard and mouse layout made for this game, and any gamepad. The mouse steers and its buttons fire, you [point and click in the menus](docs/controls.md#the-menus), and the start window has [a page to change every key and button](docs/controls.md#changing-them), also while the game runs. The game always acts on the [newest reading](docs/controls.md#the-game-acts-on-old-readings); its own reader could be four frames behind. Typed keys and mouse movement reach the game exactly as a controller script does ([controls.md](docs/controls.md)). A gamepad [shakes](docs/controls.md#vibration) when the game asks for it.
- **The game** has 1,113 reachable routines in [C](port/) plus the [controller reader](native/swd_pad.c). `python -B tools/swd_port.py coverage` checks these against the game’s reachable routine map. See [port.md](docs/port.md) for the earlier comparisons against recompiled code.
- **Library calls** use C for all 179 entries on the [measured boundary](docs/libraries.md). The player starts at [its own entry point](native/swd_program.c) and reads data from the owner’s disc.
- **Regression checks.** [The native checker](docs/native.md#check-the-native-game-with-your-own-disc) covers 21 scripts from the opening movies through all eight arenas, with standard and HD audio. The [earlier baseline](docs/startup.md) used the recompiled game.
- **Saves.** Setup configures a [memory unit](docs/saves.md) in the player folder. The native save library uses the same VMU file format as the previous player.
- **Texture packs.** `--dump-textures` saves decoded textures as PNGs. `--textures` loads replacements by texture hash. [Prepare a local pack](docs/play.md#texture-packs) with the included tools. The [Windows test](docs/native.md#full-matches-and-platform-checks) used 1,520 replacement images. Keep the original images and your pack outside the repository.
- **Quick saves.** F5 requests a save at the next supported menu, start prompt or match checkpoint. F9 restores `states/quick-native.state`. File saves are separate from the [in-process rollback history](docs/native.md#saves-and-online-play).
- **Online play with rollback.** The [Online menu](#play-online) connects players directly. Each PC simulates the match locally, predicts remote inputs and replays frames when a prediction is wrong.
- **Your own screen.** Everybody who plays online sees [their own view](docs/online.md#your-own-view) on the whole screen and hears what is around them. Players who share a computer keep the split screen.
- **Faster than the console.** There are [60 pictures a second](docs/play.md#faster-than-the-console) with three or four players too, where the console had 30, and from the menus to an arena it is three seconds instead of nine.
- **Three and four players** can share [one screen](docs/controls.md#three-and-four-players), with a controller for each, or play [online](docs/online.md#in-game-online-menu).
- **Testing.** A [full Droid Hunt](docs/saves.md#saving-after-a-match) on Windows saved the result and loaded it after restarting. [More play testing](docs/play.md#not-there-yet) is welcome.

## Goals

- Test the [Android preview](docs/roadmap.md#android) on phones and tablets, including touch controls, sound and loading a save after restarting.
- Check [online play](docs/online.md#what-has-been-tested) across separate PCs and play a full tournament with saves.
- Play it on a Mac, where so far only [the tests that need no disc](docs/native.md#what-github-checks) have run, and check controller support on physical hardware.
- Show more than 60 pictures a second on displays that can. See the [roadmap](docs/roadmap.md).

## Bring your own disc

Use your own US Dreamcast disc image (T-23003N, V1.001). Windows, Linux and macOS accept CHD or GDI. The [Android preview](#android-preview) reads a local CHD only. The repository excludes the retail executable, game assets and generated C. Keep your image and all generated files outside the checkout.

To play, take [a download](#start-playing). For development, clone the current native player and its [pinned toolkit](.gitmodules) together from GitHub.

```sh
git clone --recurse-submodules https://github.com/CodaLilitari/OpenDemolition.git
cd OpenDemolition
```

The [GitLab mirror](https://gitlab.com/codalilitari/opendemolition) is updated manually. Its [December 12 snapshot](https://gitlab.com/codalilitari/opendemolition/-/commit/32b867d1b9ef2dc2a02f9bdb265dd5b7256d9e45) predates the playable native build.

If your checkout points to that snapshot or the old repository name, set the GitHub remote with `git remote set-url origin https://github.com/CodaLilitari/OpenDemolition.git`. On a clean `main` branch, run `git pull --ff-only origin main`, then `git submodule sync` and `git submodule update --init`. Forks without a sibling toolkit can set `git config submodule.katana-recomp.url https://github.com/CodaLilitari/katana-recomp.git` before the update.

Open `OpenDemolition.pyw` to [build and set up a player](docs/play.md#build-it-yourself). The following developer checks are optional. To identify the image and list its files, substitute your own image path.

```sh
python -B tools/swd_disc.py identify ../dc-work/game.chd
python -B tools/swd_disc.py ls ../dc-work/game.chd
```

`identify` compares the boot executable with [the known build](data/known-files.json). Follow the [build guide](docs/startup.md) for extraction, strict track export, compilation and the nine default checks. Mixed CHD hunks require [libFLAC](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/chd.md). Use `--suite all --queues --texture-probes` for [an exact comparison with all 21 reference summaries](docs/startup.md#compare-a-full-report).

To explore the disc layout without running a build, see the [EXP inspector](docs/containers.md) and [disc notes](docs/disc-notes.md).

**Playing from the image.** The [native player](docs/native.md#what-runs) verifies the original `1ST_READ.BIN` and reads its tables and initialized data. All executable game routines come from the C build. Keep the separate [recompiled reference](docs/play.md#recompiled-reference) and any generated code local.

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
tools/swd_build.py                build the native player, or opt in to a separate reference
tools/check_native.py             check native pictures and sound directly from a local disc
tools/swd_port.py                 compare that code with the recompiled game, call by call and frame by frame
native/                           Demolition's own native code: file-library glue, the random seed, the controller read
play/controls.txt                 the keyboard, mouse and gamepad layout for the play build
launcher/                         the start window of the downloads, and the guide that comes with them
tools/swd_package.py              make a download for this system; swd_check_package.py looks at one and starts it
.github/workflows/build.yml       tests and downloads on GitHub, with every push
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
