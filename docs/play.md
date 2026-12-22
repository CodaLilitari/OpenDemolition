# Play it in a window

**[Download v0.4.0 with the graphical launcher](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.4.0/OpenDemolition-v0.4.0-source.zip)** | [Latest release](https://github.com/CodaLilitari/OpenDemolition/releases/latest) | [Controls](controls.md) | [Host or join a match](../README.md#play-online) | [Saves](saves.md) | [Updates](#updates)

Use the one-time setup window to build the player from your US V1.001 disc. [Katana](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md) translates the game's executable on your machine. Keep your disc files, generated code and player private. The [manual build](#build-and-run) is for developers.

## One-time setup

Download and extract [the complete v0.4.0 bundle](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.4.0/OpenDemolition-v0.4.0-source.zip) or use a [recursive checkout](../README.md#bring-your-own-disc). Check that the folder contains both `OpenDemolition.pyw` and `katana-recomp/tools/play.py`. If you have the older v0.1.0 release, extract the new bundle into a fresh folder to get the launcher.

### What you need

- Your own Dreamcast US V1.001 CHD or GDI. Keep all GDI tracks together. Some CHD files need [libFLAC](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/chd.md).
- Python 3.10 or later with Tk 8.6. The launcher uses the standard library. On Linux, Tk may be a separate `python3-tk` package.
- **Windows x64**. Use LLVM Clang with the Visual Studio C++ build tools and Windows SDK, plus the [SDL3 development ZIP](https://github.com/libsdl-org/SDL/releases) marked `VC`. Alternatively use 64-bit MinGW-w64 GCC and the `mingw` development package. Extract the SDK and select it in **Build settings**. Setup also looks for a folder called `sdl3` alongside the project folder. Use **C compiler** if automatic detection picks the wrong compiler.
- **Linux**. Install GCC or Clang, `pkg-config` and the SDL3 development package. Setup can also use an SDL3 install prefix selected under **Build settings**. v0.3.0 did not build with GCC 10 or later: `setup.log` ended in `-Werror=format-truncation`. Later versions do, and their setup can finish the job in the same player folder.
- An OpenGL 3.3 display. Keep the build tools installed for future updates.

### First launch and settings

| System | Play or set up for the first time | Reopen settings |
| --- | --- | --- |
| Windows | Double-click `OpenDemolition.pyw` | Double-click `Setup.pyw` |
| Linux | `python3 OpenDemolition.pyw` | `python3 Setup.pyw` |

Open the launcher from the extracted folder. If Windows opens a text editor, open PowerShell in that folder and run `py .\OpenDemolition.pyw` with your Python installation.

[![The v0.2.0 Windows first-launch window asks for the SDL3 folder when it cannot find one](screenshots/setup.png)](screenshots/setup.png)

1. Select **Browse** beside **Disc image** and choose the `.chd` or `.gdi` file. With a GDI, leave all the track files together.
2. Keep the suggested **Player folder** or choose an empty folder outside the extracted source folder and any Git checkout.
3. Choose **Render scale** and **Display mode**. The default is a 1280 × 960 window. **Tab** moves focus, arrows change the selected setting and **Enter** activates a control.

### Build settings

If setup asks for SDL3, choose **Build settings** at the bottom left. Browse to the unpacked **SDL3 development folder**. For the VC package, select the folder containing `include` and `lib`. For MinGW, choose the folder containing `x86_64-w64-mingw32`. Leave **C compiler** on automatic detection unless you need to point it to the matching compiler executable.

[![Build settings with separate pickers for the SDL3 development folder and the C compiler](screenshots/setup-build.png)](screenshots/setup-build.png)

Choose **Done** to return to setup. Select **Set up & play** to apply your choices and start the build. The [installer](../tools/swd_install.py) checks the boot file against [the supported version](../data/known-files.json), compiles the player and installs the controls. The first build can take several minutes. If it fails, see `setup.log` in the player folder.

**When the game asks to create a VMU save, choose Yes.** Choosing **No** disables saving for that session. Setup already configured the memory unit. See [saving and loading](saves.md#saving-now).

### Play online

Choose [Online](online.md#in-game-online-menu) below **Multi Player Games**, then **Host Game** or **Join Game**. A player on v0.2.0 or earlier needs to [update](#updates) first. Keep your disc image available. The game restarts to make the connection.

## Reopen setup

Open `OpenDemolition.pyw` to play directly. Keep the disc image in place. If you moved it, select its new location when setup opens. Use `Setup.pyw` or pass `--setup` to the launcher to change display settings or switch between player folders.

[![Player setup after installation with a disc selected and Play in the lower right](screenshots/setup-player.png)](screenshots/setup-player.png)

Select **Play** to save your choices and launch the selected player. The **Automatic update checks** switch takes effect immediately. For launch diagnostics, see `last-run.log` in the selected player folder.

The default data folder is `%LOCALAPPDATA%\OpenDemolition` on Windows or `$XDG_DATA_HOME/OpenDemolition` on Linux (usually `~/.local/share/OpenDemolition`). It holds `launcher.json` and the default `player` folder. The player folder contains `controls.txt`, `options.txt`, `disc.txt`, `saves` for [VMU saves](saves.md) and `states` for quick states. Older standalone builds can keep their own separate folders.

## Updates

**Upgrading from v0.2.0 or v0.3.x?** Save and close the game. Open **Setup.pyw → Check now → Install & play** to build the new player and transfer settings and VMU saves. If you come from v0.2.0, look for **Online** below **Multi Player Games** after the update. If you downloaded the ZIP manually, open the new **Setup.pyw** and choose a new empty **Player folder** before setup. Opening the old player folder reuses the older game.

After first launch, open [Setup.pyw](../Setup.pyw) and choose **Check now**. You can also run `python OpenDemolition.pyw --check-updates` on Windows or `python3 OpenDemolition.pyw --check-updates` on Linux. Checking before setup only reports whether a release is available.

**Automatic update checks** are off by default. Turn them on to check GitHub at startup. The launcher skips checks for 24 hours after a successful one. An unsuccessful check still lets you play offline.

**Before updating, save in-game and quit the player.** When an update is available, choose **Install & play** to approve the download and local build. You can also defer. The [downloader](../tools/swd_release.py) rechecks the stable release, exact ZIP name, size and SHA-256 digest supplied by GitHub before extracting. Installing runs build tools from that release. The updater sends no disc image, path or save data to GitHub.

The [updater](../tools/swd_update.py) builds from your image under the data folder, keeps the old installation and copies your controls, options and standard VMU `saves/*.bin`. Quick states can depend on the exact runtime and stay with the old build. Custom texture packs and other extras may need their paths adjusted. New versions live under `versions/vX.Y.Z/player` with their source in the adjacent `source` folder. Your original launcher follows the selected player. For newer launcher features open the launcher in the updated `source` folder. To update an [MCP client](agent.md), point it at the new `source/tools/swd_mcp.py` and restart the server. To go back, choose the previous player folder in **Setup**. Saves in the two folders evolve independently.

**Manual downloads.** Opening a new copy of the launcher can still start the previously selected player. To upgrade with save transfer, use **Check now** and approve **Install & play**. For an independent build, choose a fresh empty player folder under **Player folder**. If you started with v0.1.0, keep its separate save folder and back up your VMU files before moving any progress.

**Release packaging.** From a clean recursive checkout at the release commit, export the two tracked trees to a fresh folder outside Git. Confirm the Katana checkout matches the pinned submodule. Use [swd_bundle.py](../tools/swd_bundle.py) to make the ZIP. For example, with the output folder already created, run the following from the repository root.

```sh
git archive --output=../release/game.tar HEAD
git -C katana-recomp archive --output=../../release/katana.tar HEAD
python -B tools/swd_bundle.py ../release/game.tar ../release/katana.tar ../release/OpenDemolition-v0.4.0-source.zip
```

The ZIP must match `VERSION.txt`. An installed release updates by calling the new bundle's `katana-recomp/tools/play.py` with its own older arguments. The ZIP places [a compatibility script](../tools/swd_bundle_play.py) there and preserves the original toolkit script as `katana_play.py` beside it. For the installers' calls only, the script adds what they leave out: whatever [`native/player.csv`](../native/player.csv) lists that they did not know of, and `--allow-warnings` for v0.2.0 and v0.3.0. That list says which of our own code goes into a player; add a table and its C file there to ship them. The [port](port.md) is not in the list, because installers up to v0.4.0's refuse files outside `native/` there; the script and the installer add `native/port-us-v1.001.csv` and `port/*.c` themselves. [Tests](../tests/test_swd_bundle.py) cover each installer. GitHub's automatic source archives omit the toolkit.

Tag the release commit, make the GitHub release as a draft with the ZIP and a `SHA256SUMS.txt`, compare the digest GitHub reports with your own, and only then publish it as the latest release. The updater reads the latest stable release and nothing else, so it never sees one without its ZIP.

For offline automation, see [agent controls and MCP](agent.md).

## Build and run

These developer commands build the baseline player without the game-specific Online menu and without the [port](port.md#working-on-it). Use [one-time setup](#one-time-setup) for the release player.

You need the boot file and tracks from [Build once](startup.md#build-once), Python 3.10+, GCC or Clang, and [SDL3](https://github.com/libsdl-org/SDL/releases) development files (see [Katana's notes for each platform](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#build-and-run)).

```sh
python -B katana-recomp/tools/play.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --sdl PATH_TO_SDL3
PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN --disc ../dc-work/tracks --cdda ../dc-work/cdda --bindings play/controls.txt \
    --memory ../dc-work/saves
```

`--memory` is the folder for the [memory unit](saves.md) the game saves to; leave it out and the game finds none. `--bindings play/controls.txt` is the [keyboard, mouse and gamepad layout](controls.md) made for this game; leave it out for Katana's built-in one, which has no mouse. `--cdda` is where the disc's eleven music tracks are, [exported once](sound.md#make-a-render) with `dcdisc.py audio`. Leave it out and the game plays without music. `--ramp 2` softens the clicks of sudden level and pan changes; it is [an experiment](sound.md#the-ramp-experiment) and off by default.

Omit `--sdl` where `pkg-config` knows SDL3. Add `--scale 3` or `--fullscreen` to taste; the default draws at 1280 × 960.

### From the image

Builds from Katana 7dbe099 on read the disc image itself, music included, and need neither the track folder nor `--cdda`. Give the image instead of the boot file: `PATH_TO/kr_play ../dc-work/game.chd --bindings play/controls.txt --memory ../dc-work/saves`. This is Katana's [player mode](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#player-mode). The program reads `1ST_READ.BIN` from the image and plays only if its SHA-256 is the one the build was made from (`5a2e46e7…efbace0f`). It reads `options.txt` beside itself first, and writes its log to `last-run.log` there. Started with nothing, it looks in `disc.txt`, then for the only image beside it or in a `disc` folder there, and otherwise opens a file dialog. `SWD_INSTANT_FILES` still comes from the environment.

On Linux on 15 December, the [drive script](online.md) played this way from the CHD gave the same `KR_STATE_HASHES` as from the track folder at all 4,699 frames. A GDI made from the same image gave the same sectors and music ([Katana's notes](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/disc-images.md)). On 19 December 2026, the setup launcher built a Windows player from the US V1.001 CHD with Clang, SDL3 3.4.22 and [Katana b5047ea](https://github.com/CodaLilitari/katana-recomp/commit/b5047eaa88b27c0a8d1f27ee75d96c2c8ebed8f9). First launch and relaunch on an RTX 5070 Ti each drew all 187 render requests over 240 muted frames at scale 1. See the [agent checks](agent.md#verified-behavior) for longer runs.

**On the native file library.** The same build with the game's file library replaced by [Katana's native one](files.md):

```sh
python -B katana-recomp/tools/play.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --sdl PATH_TO_SDL3 \
    --overrides native/files-us-v1.001.csv --overrides native/seed-us-v1.001.csv --overrides native/pad-us-v1.001.csv \
    --native native/swd_files.c --native native/swd_seed.c --native native/swd_pad.c
SWD_INSTANT_FILES=1 PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN --disc ../dc-work/tracks \
    --cdda ../dc-work/cdda --bindings play/controls.txt
```

Add `--overrides native/backup-us-v1.001.csv --native native/swd_backup.c` for [Katana's native save library](saves.md#the-native-library) as well; with `--memory` it saves to the same units, byte for byte as the game's own library would. No Windows build has it yet.

`SWD_INSTANT_FILES=1` makes reads [instant](files.md#instant-reads): a level is reached about three seconds sooner. Leave it out and the library keeps the timing of the game's own. `native/swd_pad.c` gives the game the newest controller reading each time instead of one up to seven frames old; [controls.md](controls.md#the-game-acts-on-old-readings) has why that happens and what it changes. `SWD_FRESH_INPUT=0` has it run the game's own code. (Before 21 December it did so unless `SWD_FRESH_INPUT=1` was set.) On Linux this build was run without a display through the logos, the menus and a load of the Desert level (4,400 frames of the `steer` script, 3,579 frames drawn, with instant reads), and ended cleanly. That is all that has been checked of it: nobody has looked at it or played it, the pinned frame comparisons below are the baseline's, and its Windows builds have never been run. Both are in `Downloads\OpenDemolition-play` on Andrei's PC: `kr_play-native.exe` with `play-native.bat` (from OpenDemolition e905e01 and Katana 4469bef), and since 15 December `kr_play-controls.exe` with `play-controls.bat` and `controls.txt` (the seventh build: the controller table and the new input, with `SWD_INSTANT_FILES` and `SWD_FRESH_INPUT` set; from OpenDemolition 421e690 and Katana d7e9cde; the executable's SHA-256 is `400324a5…167fc7cb`). The ninth build, `kr_play-saves.exe` with `play-saves.bat` and `play-saves-two-players.bat`, is the eighth with Katana 3f42a9a: the same settings, and `--memory` pointing at a `saves` folder beside it (SHA-256 `f7f3fd20…8e8d26e9`). Its `check-saves.bat` runs the two scripted starts of [the save check](saves.md#what-the-game-writes) with the baseline's timing; on 15 December they made the same unit as the Linux builds, byte for byte. Nobody has saved by hand with it yet.

## Input

With `--bindings play/controls.txt`:

| To | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Drive | W A S D or the arrow keys; the mouse steers | D-pad or left stick; A accelerates, X brakes |
| Fire the laser, the weapon | Left and right mouse buttons (or Left Ctrl, Left Shift) | Right and left triggers |
| Choose a target, look behind | Mouse wheel (or F), R | B, Y |
| Menus | W A S D, Space to accept, Enter for Start | D-pad, A, Start |

Esc quits, F10 lets go of the mouse, F11 is full screen, F12 saves the frame and Tab held runs fast. [controls.md](controls.md) has the whole layout, what the game does with each control and the measurements behind the mouse's steering. Every gamepad connected plays, and the window holds the mouse while the game runs.

**Checked on 15 December 2026, on Linux.** The play build on the native file library (`SWD_INSTANT_FILES=1`, the baseline's seed) was run twice to frame 4,420 without a display:

- **Scripted.** Once with the startup cases' controller script, then Up from frame 4,000, a mouse movement of 300 counts at 4,100 (as the stick positions the input code gives for it) and the right trigger from 4,250 to 4,300.
- **Staged.** Once with the same things staged through SDL as a person would do them: key presses, then the mouse moving and its left button, through `play/controls.txt`.
- **The result.** The frames drawn for render requests 3,250, 3,330, 3,410, 3,490 and 3,560 were identical to the byte, and so were the runs' totals (3,599 requests, 7,050,236 triangles). Those requests are at frames 4,071 to 4,381: before the mouse moved, during the turn and after the shots.
- **The first attempt differed in every frame.** Staged input was counted by the window's own calls and reached the game one frame before the script's. So the whole game ran a frame ahead: the level loaded 3,333,275 cycles sooner, and each numbered render request showed another moment. The opponents were the same (the same bundle mask, `800002c7`, on the trace build). Katana now counts both the same way, and its own test covers it.

This shows that a person's keys and mouse reach the game exactly as a controller script does. Whether the layout feels right needs hands on it.

From power-on the game plays the LucasArts, Activision and Luxoflux logo movies (Start skips them), shows the title screen, and after Start says that no VMU was detected and asks whether to continue with saving disabled. Choose Yes with Left and A to reach the main menu.

With `--memory saves` there is a memory unit, `saves/A1.bin`, made the first time. Then the game offers to create its save instead: Yes (Left, then A) writes it, and at every later start the game loads it and says so. [saves.md](saves.md) has what it writes and how that is checked.

### Texture packs

`--dump-textures FOLDER` writes the game's textures as PNG images as they are drawn, each once, named for [Katana's texture packs](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#texture-packs). Paint over copies of them at any size, keep the sixteen hex digits at the end of each name, and play with `--textures` pointing at the folder of new images. A pack is made from the game's art: share it apart from this repository, never in it.

Demolition's textures are mostly 64 × 64 and 128 × 128; on the way into the Desert level the `steer` script draws 306 of them, and the sky is 512 × 512. Some are drawn with more than one palette, each a texture of its own: the gauge at the top right is two, `128x128-3ab5855cabaadc75` and `128x128-472309eadb50afe5`. `--probe X,Y` with `--shot` prints the digest of every texture under a pixel, and with `--dump-textures` writes them, which is how to find one. On 15 December a pack of three (the sky at four times the size, grey with a grid painted on it, and both palettes of the gauge with their colours turned round) showed in the Desert frame of request 3,500, and nothing else changed: the run's requests, triangles and texture decodes were the same as without it.

**The tenth Windows build** has it: `kr_play-textures.exe` in `Downloads\OpenDemolition-play` on Andrei's PC, with every native table (files, seed, pad and saves), from OpenDemolition 7d36890 and Katana 3dfbc4b (SHA-256 `6414d56e…a2fa41`). `play-textures.bat` plays it with the pack in the `textures` folder beside it and the same `saves` folder as the ninth build; `dump-textures.bat` also writes the textures to `textures-as-drawn`; `README-textures.txt` says how to make a pack; `textures-demo` is the three-image pack above. Its `check-textures.bat` ran the same two scripted runs there on 15 December: the same requests, triangles and decodes as on Linux, 350 textures written of which 348 were the same files as Linux's, byte for byte (the other two are the frame the game reads back at a transition, which each GPU draws a little differently, so they are no use in a pack), and the pack's frame within 8/255 of Linux's in every pixel. Nobody has made a pack by hand yet.

Later Windows builds on Andrei's PC are described where their features are: the HD pack in the section above (`kr_play-hd.exe`), save states and the frames read back on the CPU in [state.md](state.md) (the twelfth and thirteenth), online play and rollback in [online.md](online.md) (the fourteenth to the eighteenth).

**Every arena, from scripts.** Since [Katana 4acb75a](https://github.com/CodaLilitari/katana-recomp/commit/4acb75a) a dump leaves out such copies of a frame read back, and writes `textures.tsv`, a list of how the game draws each texture. [`tools/dump_textures.py`](../tools/dump_textures.py) runs the eight [arena cases](arenas.md) and the three selection controls, each followed by a drive around the arena (forward turning right, forward, forward turning left, forward), into one folder:

```sh
python -B tools/dump_textures.py PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks textures-dump
```

On 15 December the Linux play build with every native table wrote 1,551 textures in the eleven runs (6,700 frames each, 25 minutes under Xvfb), 13 MB: Desert 362, then Hoth 240 more, Naboo 90, Death Star 250, Dagobah 99, Mos Eisley 267, Yavin 4 81, Cloud City 117, and the selection controls, which pick other characters, 30, 14 and 1. Each run left out 6 to 18 decodes of a read-back frame. 721 are 64 × 64 and 403 are 128 × 128. By the list, 1,032 are ARGB1555 (667 of all of them VQ-compressed), 491 paletted with 8 bits and ARGB8888 entries, 14 YUV, 10 paletted with 4 bits and 4 ARGB4444; 232 repeat in at least one direction and 6 mirror; 815 are drawn only opaque and 729 only translucent, none punch-through; 736 have their alpha seen; 26 are point-sampled. That is all the arenas from their starting points and a minute's drive, not every texture in the game: the rest of the characters, the menus not visited, and whatever the drives did not pass. Playing with `--dump-textures` into the same folder adds them.

**Made bigger by a model.** Katana's [`tools/upscale_pack.py`](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#upscaling-a-dump-with-a-model) makes a pack from such a dump with an image model. On Andrei's PC (RTX 5070 Ti, the Python of his Krita AI install: torch 2.13 with CUDA 13.0, spandrel 0.4.2), five 4× models made 17 of the Desert's textures four times the size: metal, rock, sand, faces, cut-outs, the sky, the menu font and an explosion. Red compared them at full size:

| Model | Licence | What it did to Demolition's textures |
| --- | --- | --- |
| [4x-PBRify_UpscalerV4](https://openmodeldb.info/models/4x-PBRify-UpscalerV4) (DAT2) | CC0 | Took away the VQ blocks, kept edges and cut-outs clean, added no grain. Chosen. |
| [4xTextures_GTAV_rgt-s_dither](https://openmodeldb.info/models/4x-Textures-GTAV-rgt-s-dither) (RGT-S) | CC-BY-4.0 | Softer; kept some blocks; turned the white font pinkish. |
| DRCT-L ×4 | | Enlarged the VQ blocks faithfully, with grain. |
| NMKD Superscale | | Sharp, with grain and streaks. |
| RealESRNet ×4plus | BSD-3-Clause | Clean but blurred. |

PBRify V4 took about a quarter of a second for a 64 × 64 or 128 × 128 texture in bf16, twice that with alpha, and 4.2 s for the 512 × 512 sky. RGT and DRCT failed in bf16 until the tool fell back to fp32 for models that do. The models and every image they made stay on that PC: a pack is the game's art.

**The pack, and the eleventh Windows build.** PBRify V4 then made the whole dump four times the size on that PC: 1,532 images in 12 minutes, 338 MB; the other 19 textures were in one colour or invisible and were left out. `kr_play-hd.exe` in `Downloads\OpenDemolition-play` is the tenth build with Katana's play files of [5d883b4](https://github.com/CodaLilitari/katana-recomp/commit/5d883b4) relinked in (the pack read in the background, the list, read-back frames left out, anisotropic filtering), SHA-256 `e95165b9…7fb71`. `play-hd.bat` plays it with the pack at scale 3; `play-hd-and-dump.bat` also writes what the pack lacks to `textures-more`, which `make-pack.bat` then upscales too; `README-hd.txt` says the rest. Its `check-hd.bat` ran four scripted runs there on 15 December, on the RTX 5070 Ti (NVIDIA 621.47, 16× anisotropic filtering):

| Run | Pack | Requests | Decodes | Images read | Waited |
| --- | --- | ---: | ---: | --- | --- |
| `steer` into the Desert, scale 2 | waited for | 3,579 | 740 | 338 in 1,775 ms | all of it, on the game's thread |
| the same | none | 3,579 | 740 | | |
| the same, at the game's own pace | in the background | 3,579 | 740 | the whole pack, 1,532 in 6.1 s on 4 threads | none: 2 textures showed as they were until their image came |
| Death Star and a drive | waited for | 5,859 | 1,500 | 594 in 1,956 ms | all of it |

The pack changed nothing else: requests, triangles (7,135,216) and decodes were the same with it as without. The first frames with it showed the Desert's ground ahead far blurrier than without: with mipmaps and only trilinear filtering, the tracks in the sand all but went. Anisotropic filtering, added to Katana for it, brought them back sharper than the original's; the speeder, the vaporators and the Death Star's girders and wall panels are cleaner than before. Nobody has played with it yet, and the frames were looked at by Red only.

## What has been checked

[`tools/check_play.py`](../tools/check_play.py) runs a case's controller script through both builds. The trace build renders the case's reference request on the CPU, verified against the [pinned digests](preview.md#measurements); the play build saves the frame it drew on the GPU for the same request; the two images are compared pixel by pixel. A case passes when at least 98% of pixels are within 8/255 per channel.

```sh
python -B tools/check_play.py PATH_TO/kr_play PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --suite arenas
```

It needs a display; on Linux without one it uses `xvfb-run`. With Mesa's software renderer a case takes about a minute.

On 14 December 2026, with Katana [37f8f3a](https://github.com/CodaLilitari/katana-recomp/commit/37f8f3a), GCC 13.3 on Linux, SDL 3.4.22 and Mesa llvmpipe 25.2 under Xvfb:

| Case | Request | Identical pixels | Within 8/255 | Pixels beyond |
| --- | ---: | ---: | ---: | ---: |
| `logos` (third logo movie) | 1,733 | 92.41% | 100.00% | 0 |
| `retry` | 69 | 100.00% | 100.00% | 0 |
| `shell` (main menu) | 2,693 | 90.38% | 100.00% | 3 |
| `select` (black transition) | 2,683 | 100.00% | 100.00% | 0 |
| `select1` | 2,683 | 99.96% | 100.00% | 0 |
| `desert` (loading) | 2,994 | 100.00% | 100.00% | 0 |
| `frames` (Desert) | 3,785 | 74.84% | 100.00% | 6 |
| `pause` | 3,784 | 92.35% | 100.00% | 1 |
| `resume` | 3,783 | 73.38% | 100.00% | 4 |
| `hoth` | 3,730 | 73.34% | 100.00% | 7 |
| `naboo` | 3,767 | 75.25% | 100.00% | 5 |
| `deathstar` | 3,768 | 77.99% | 100.00% | 10 |
| `dagobah` | 3,702 | 55.25% | 100.00% | 7 |
| `moseisley` | 3,798 | 64.88% | 98.73% | 3,898 |
| `yavin4` | 3,722 | 67.54% | 99.99% | 27 |
| `cloudcity` | 3,784 | 73.35% | 100.00% | 9 |

- **The play build follows the trace build.** Built with `-O2` and no tracing, it drew a matching frame at the trace build's render-request number in every case, and its Desert run reached request 3,785 at frame 4,650 as the trace build does.
- **Mos Eisley's 3,898 pixels** are two patches of ground beside the road where two translucent decals lie in the same plane (`--probe 420,330` lists them: texture `0x900AA5E8`, depths 85.7545 and 85.7537). The CPU preview orders them per pixel and the GPU renderer per triangle, so they blend in the other order. Hardware would break that tie by its own rounding.
- **Pacing:** 600 frames with the wait enabled took 10.2 s.
- These compare one renderer of ours with another. Neither has been compared with a console, and a software OpenGL driver is not a graphics card.
- **Agreement is not correctness.** Until 14 December both renderers agreed on logo movies made of flat green blocks. The cause was in the runtime, not in either renderer ([the corrected `logos` reference](preview.md#the-logos-reference-changed-on-14-december) has the story), and it was found by looking at the window.

## Not there yet

- **Ears on the sound.** Effects, movie soundtracks, voice streams and the music are [mixed](sound.md) and played through SDL3 (`--mute` to switch off). The program prints two lines about [its queue to the sound device](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#sound), at start and at exit; send them along with what you hear. Coda captured the first build's output and found holes in it, which changed the queue; nobody has heard the build since, and nobody has heard any build through speakers.
- **The save after a match.** The game creates and loads its save through `--memory`, but no run has yet played a match and saved what it changed.
- **Long Windows sessions.** The [v0.2.0 setup and arena checks](agent.md#verified-behavior) reached all eight arenas. Coda ran the MinGW build on Windows on 14 December (NVIDIA RTX 5070 Ti, driver 621.47, OpenGL 3.3): 600 paced frames, every render request drawn, and four captures within 8/255 of the CPU preview for 98.7% to 100% of pixels. A whole match, a controller and long sessions are untested there.
- **Per-pixel sorting of translucent polygons**, modifier volumes and the other [renderer differences](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#the-gpu-renderer).
- **Three and four players** have not been tried, though Katana now gives the game four controllers; [two players](controls.md#two-players) have. Vibration and widescreen are not done either.
- **Hands on the controls.** [Keyboard, mouse and gamepad](controls.md) reach the game as tested above, but nobody has played with them, and no real gamepad has been connected to any build.
- **Play itself.** The checks stop a few seconds into each arena. Whether a whole match plays correctly is the next thing to find out by playing.
