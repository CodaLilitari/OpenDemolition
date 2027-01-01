# Play it in a window

**[Download v0.8.0](../README.md#start-playing)** for Windows, Linux or macOS, or [build it yourself](#build-it-yourself). Both have the same [native C player](native.md).

[Latest release](https://github.com/CodaLilitari/OpenDemolition/releases/latest) · [Controls](controls.md) · [Online play](../README.md#play-online) · [Saves](saves.md) · [Updates](#updates) · [Enhancements](#optional-enhancements)

## The downloads

A download has the game, its start window and SDL3, and nothing from the disc. It needs:

- **Your own Dreamcast US V1.001 disc** as a CHD or GDI image. Keep all track files of a GDI beside it, and the image where it is.
- **OpenGL 3.3**, which every graphics card of the last ten years has.
- **Windows** 10 or 11, 64-bit. **Linux**, 64-bit, with glibc 2.35 or later: Ubuntu 22.04, Fedora 36, Debian 12 or newer. **macOS** 11 or later, with an Apple chip or an Intel one.

Unpack the whole of it into a folder that you can write to. On Windows that means not into `Program Files`, and not started from inside the ZIP.

### The start window

[![The start window: disc image, render scale, picture, display mode, enhancements, the two games, Controls, Game folder and Play](screenshots/start.png)](screenshots/start.png)

**OpenDemolition** shows it the first time, and starts the game at once after that. **OpenDemolition-Setup** always shows it.

- **Disc image.** Choose Browse, or drop the file onto the window. It is looked at with [the game's own reader](../launcher/disc.c), so what is right here is right there. For another disc it says which one that is.
- **Render scale** sets the internal resolution from 1× to 8× the console's 640 × 480. The initial window uses at most 2×. You can resize it or use full screen independently.
- **Picture** is 4:3, as on the console, or [widescreen](#widescreen), which fills whatever window or screen it has.
- **Enhancements** has the [HD options](#optional-enhancements), all of them off to begin with.
- **Game** is the [native port](native.md) or the [recompiled](#the-recompiled-game) one.
- **Controls** has [a page](screenshots/start-controls.png) for keys, mouse and gamepad, where you [change them](controls.md#changing-them).
- **Game folder** opens the folder with the saves. **Look for updates** opens the release page in your browser. The program itself connects to nothing, except for [online play](online.md).

Tab and the arrow keys go from one thing to the next, Enter chooses, and a gamepad does the same with its D-pad and A.

| File beside the program | What it has |
| --- | --- |
| `saves` | The [memory unit](saves.md), `A1.bin` |
| `states` | The moment kept with F5 |
| `controls.txt`, `options.txt` | Yours to change, the first one also with **Controls**. They are made when they are missing, so deleting one brings the usual one back. |
| `settings.txt`, `disc.txt` | What was chosen in the start window |
| `last-run.log` | What the game said the last time, for a report |

None of these are in the download. In a terminal, `OpenDemolition` hands on whatever it is given: `OpenDemolition --host 7845` [hosts a match](../README.md#optional-command-line-play).

### If your system does not know the program

The programs are not signed with a certificate that Microsoft or Apple would recognize. Compare the download with `SHA256SUMS.txt` on the [release page](https://github.com/CodaLilitari/OpenDemolition/releases/latest) before you allow it.

- **Windows** may show "Windows protected your PC". Choose **More info**, then **Run anyway**.
- **macOS** will not open it at first. In Terminal type `xattr -dr com.apple.quarantine` and a space, drag the unpacked folder into the window and press Return.
- **Linux** desktops often do not start programs by a double click. Type `./OpenDemolition` in a terminal there.

### From a version that was built on your computer

v0.5.0 and earlier were built by `Setup.pyw` into a [player folder](#reopen-setup). Save in the game there and quit. When you choose **Play** in the start window for the first time, it finds that folder and offers to copy its saves and controls. The older one keeps its own. Once the new one has a save it does not ask any more.

By hand it is the files in `saves` that go into `saves` beside the download, and `controls.txt` if you had changed it. That is also the way for a player that you had built in a data folder of your own. Moments kept with F5 stay with the version that made them.

### The same program from the same source

[GitHub builds every download](../.github/workflows/build.yml) from the public source, and [looks at each](../tools/swd_check_package.py) before anybody gets it: that nothing is in it that should not be, and that it starts on Windows, Linux and macOS. With the compiler used there (MinGW GCC 13.2 of Ubuntu 24.04) the programs in the Windows download come out the same to the last byte on any computer. Only how tightly the ZIP is packed depends on the Python that packs it.

```sh
python3 -B tools/swd_package.py --sdl SDL3-3.4.22 --cc x86_64-w64-mingw32-gcc --scratch ../dc-work/package --out ../dc-work/downloads
```

`SDL3-3.4.22` is the unpacked [`SDL3-devel-3.4.22-mingw.tar.gz`](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22). For the system that you are on, give the folder that SDL3 was installed to and leave `--cc` out.

## Build it yourself

**[The source ZIP](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.8.0/OpenDemolition-v0.8.0-source.zip)** has the source, the pinned Katana toolkit and a setup window that builds the player on your computer. Older versions [update themselves](#updates) with it.

## One-time setup

Extract the complete source ZIP, or clone this revision with its pinned Katana submodule. GitHub’s automatic archives omit the toolkit. When installing manually, choose an empty **Player folder**. Setup reuses an existing player in a folder it already owns.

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

[![The setup window at the first start, with the disc image still to choose](screenshots/setup.png)](screenshots/setup.png)

1. Select **Browse** beside **Disc image** and choose the `.chd` or `.gdi` file. With a GDI, leave all the track files together.
2. Keep the suggested **Player folder** or choose an empty folder outside the extracted source folder and any Git checkout.
3. Choose **Render scale**, **Picture**, **Display mode** and the [**Game**](#the-recompiled-game). To begin with it is the native port in a 1280 × 960 window. **Tab** moves focus, arrows change the selected setting and **Enter** activates a control.

### Build settings

If setup asks for SDL3, choose **Build settings** at the bottom left. Browse to the unpacked **SDL3 development folder**. For the VC package, select the folder containing `include` and `lib`. For MinGW, choose the folder containing `x86_64-w64-mingw32`. Leave **C compiler** on automatic detection unless you need to point it to the matching compiler executable.

[![Build settings with separate pickers for the SDL3 development folder and the C compiler](screenshots/setup-build.png)](screenshots/setup-build.png)

Choose **Done** to return to setup. Select **Set up & play** to apply your choices and start the build. The [installer](../tools/swd_install.py) checks the boot file against [the supported version](../data/known-files.json), compiles the player and installs the controls. The first build can take several minutes. If it fails, see `setup.log` in the player folder.

**When the game asks to create a VMU save, choose Yes.** Choosing **No** disables saving for that session. Setup already configured the memory unit. See [saving and loading](saves.md#saving-now).

### Play online

Choose [Online](online.md#in-game-online-menu) below **Multi Player Games**, then **Host Game** or **Join Game**. All players need the same native build and game settings. Keep your disc image available. The game restarts to make the connection.

## Reopen setup

Open `OpenDemolition.pyw` to play directly. Keep the disc image in place. If you moved it, select its new location when setup opens. Use `Setup.pyw` or pass `--setup` to the launcher to change display settings or switch between player folders.

[![Player setup after installation with a disc selected and Play in the lower right](screenshots/setup-player.png)](screenshots/setup-player.png)

Select **Play** to save your choices and launch the selected player. The **Automatic update checks** switch takes effect immediately. For launch diagnostics, see `last-run.log` in the selected player folder.

The default data folder is `%LOCALAPPDATA%\OpenDemolition` on Windows or `$XDG_DATA_HOME/OpenDemolition` on Linux (usually `~/.local/share/OpenDemolition`). It holds `launcher.json` and the default `player` folder. The player folder contains `controls.txt`, `options.txt`, `disc.txt`, `saves` for [VMU saves](saves.md) and `states` for quick states. Older standalone builds can keep their own separate folders.

## Widescreen

| 4:3 | The same moment in 16:9 |
| --- | --- |
| [![Tatooine in 4:3](screenshots/tatooine.jpg)](screenshots/tatooine.jpg) | [![The same on a wider picture: the Sarlacc at the left and a shot at the right are in sight](screenshots/tatooine-wide.jpg)](screenshots/tatooine-wide.jpg) |

Choose **Widescreen** under **Picture** in the start window (since v0.6.0). In a match you see more of the arena at the left and at the right, as if the console's picture went on there. Nothing is stretched or cut off at the top. The picture takes the shape of your window or screen, up to four times as wide as high, and follows when you change that. What lies over the arena, the radar and the weapon, moves out with the edges as far as on a 16:9 screen, so that it stays in sight on a wider one.

With two to four players on one screen each view gets wider. Online each player chooses their own, for [their own view](online.md#your-own-view): a match is the same with 4:3 on one PC and 16:9 on the other. F5 and F9 work across both, too.

| [![Yavin 4 in 16:9](screenshots/yavin4-wide.jpg)](screenshots/yavin4-wide.jpg) | [![Four players on Hoth in 16:9](screenshots/four-players-wide.jpg)](screenshots/four-players-wide.jpg) |
| --- | --- |

The menus show more of Jabba's palace. Films, the title and the loading screens stay 4:3, with black at both sides.

| Command line | |
| --- | --- |
| `--aspect window` | the window's own shape. This is what the start window asks for. |
| `--aspect 16:9`, `--aspect 64:27`, … | always that shape, whatever the window has |

**How it works.** The game draws 640 by 480 pixels and leaves out whatever is not seen there. So for a wider window the port draws [each picture of a match twice](../port/wide.h): once as ever, and once with more at both sides, which only the window gets. Everything that the second time has changed in the game's memory [is undone](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/state.md#aside). That is why the game, the comparisons with the original and the other players never notice. It takes about a millisecond a frame. The [recompiled game](#the-recompiled-game) cannot do this. There only the menus fill the window.

One of the original's mistakes is put right in this picture. With several views the game puts what it cuts off near the camera in the wrong place, as if there were only one. In 4:3 that is as it was.

## Faster than the console

*Since v0.7.0.* A PC has time that the console did not have. In three places a player gets something of it:

| | As the game had it | Now | The old way |
| --- | --- | --- | --- |
| Three or four players, or two views one above the other | 30 pictures a second | 60 | `SWD_FULL_RATE=0` |
| From the menus to **Press A to start** | 8.5 to 11 seconds | 3 seconds | `SWD_QUICK_LOADING=0` |
| The controls | up to seven frames old | [the newest reading](controls.md#the-game-acts-on-old-readings), since v0.4.0 | `SWD_FRESH_INPUT=0` |

A match goes as fast as ever, since the game counts time and not pictures. The page with an arena's name and a tip still waits for **A**, so there is time to read it. Online everybody gets what all of them have, which their players settle as they connect.

The old ways are environment variables. `--classic`, a line of its own in `options.txt`, is all three of them, and the original main menu without **Online** as well. The [recompiled game](#the-recompiled-game) has only the newest reading.

The times are those of the test runner, for all eight arenas. The game's own seconds were with a disc drive that answers at once, so a real console took longer. What is left is mostly the last picture of the menus, which takes a second and a half to leave.

## The recompiled game

OpenDemolition began as a recompilation: the Dreamcast program itself, turned into a PC program. [The port](native.md) has replaced that, routine by routine, and both can be played. Choose **Recompiled** under **Game** in the start window for the older way (since v0.6.0).

| | Native port | Recompiled |
| --- | --- | --- |
| What plays | The game as C source, [`port/`](../port/) | The program on your disc, translated |
| Widescreen | yes | no, the picture is 4:3 as on the console |
| [60 pictures a second in every match, shorter loading](#faster-than-the-console) | yes | no |
| Online menu, newest reading of the controls, vibration, enhancements, saves | yes | yes |
| F5 and F9 | `quick-native.state` | `quick.state` |
| Online | with others who play the port | with others who play the recompiled one |

Take the port to play. The other one is there for whoever wants the original, and to find out whose fault something is: if it goes wrong in the port and not there, it is ours. Please tell us then.

**Nothing of the game is in the download**, so `OpenDemolition-recompiled` cannot have it translated already, as a program that somebody compiled at home would. It has [Katana's recompiler](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/translate.md) instead. When it starts it reads the program from your disc image, turns all of its 4,480 routines into code for your processor and then plays. That takes a fraction of a second, needs no compiler, and leaves no files behind. Only [our menu](../native/swd_online.c) and [our reader of the controllers](../native/swd_pad.c) are C.

`Setup.pyw` has the same choice, and builds the player for it when it is played for the first time. By hand:

```sh
python -B tools/swd_build.py --recompiled --scratch ../dc-work/recompiled --sdl PATH_TO_SDL3
```

That needs no disc. The [recompiled reference](#recompiled-reference) for developers does: it has nothing replaced, not even the menu.

## Optional enhancements

[![The enhancements in the start window](screenshots/start-enhancements.png)](screenshots/start-enhancements.png)

To keep a player that you built as it is, build in a new empty player folder. Setup reuses an existing executable even if the source changes. On Windows, run `python -B Setup.pyw --data-dir D:\Games\DemolitionHD` for a separate profile, then use the same `--data-dir` with `OpenDemolition.pyw`. Store profiles and texture packs outside Git. Standard setup and the ordinary mix remain the defaults.

Open **Enhancements** in the start window, or in **Setup.pyw** if you built the player yourself. Choose **Done**, then **Play** to save your selections. **Turn all off** remembers the pack location. Manual settings in `options.txt` still apply.

**Try 4K once.** Select **Native port → Enhancements → Use 4K for one launch → Done → Play 4K**. The next launch uses your usual graphics settings. You can also choose **Restore my settings** before starting. Changing the render scale or one of the preset's options cancels the preset. Your aspect ratio, display mode, audio, texture pack and preload choices stay as you set them.

The preset draws at 8× (5120 × 3840 for a 640 × 480 scene in 4:3), with 4× MSAA, 16× surface filtering, the HD final picture, linear light, 20% sharpening and 2160p cinematics. It fits that picture to your window or screen and leaves the monitor mode alone. You can try it on a smaller display too. This combination needs substantial graphics memory, especially in widescreen. If frames arrive late, try 3× scale with 4× MSAA or turn MSAA off.

**From the command line**, add `--quality-4k` to the downloaded launcher or the source setup tool for one native launch. The individual switches below go to the player. Surface filtering, linear light and sharpening are offered on the native player. The [recompiled reference](#the-recompiled-game) keeps its existing graphics options.

| Control | Command line | Effect |
| --- | --- | --- |
| HD texture pack | `--textures FOLDER` | Choose the folder of [replacement PNGs](#texture-packs). Select **Stream** to read images during play. Original art stays visible for missing images and while replacements load. |
| Preload textures | Add `--preload-textures` | Tap the same control again for **Preload**. Wait at the progress bar to put up to 2 GiB of images and mipmaps in video memory before the first frame. Press **Esc** to stream the rest. |
| Anti-aliasing | `--msaa 4` | Smooth polygon boundaries. 0, 2, 4 and 8 are accepted. |
| Surface filter | `--surface-filter 16` | Choose 0, 2, 4, 8 or 16. Anisotropic filtering keeps ground textures clearer at shallow angles. It applies to smooth, mipmapped opaque surfaces using original textures. Pack filtering is independent. |
| Final picture | `--hd-picture` | Filter the completed image as it fits the window, including corner smoothing at 1:1 and clamped cubic enlargement. The internal render and the game's readback stay separate. |
| Linear light | `--linear-light` | Average brightness in linear light when reducing the picture. Use `--no-linear-light` to turn it off. |
| Sharpening | `--sharpen 20` | Add detail after scaling. The player accepts 0–100, with 0 off. This and linear light enable the HD final picture. Turning **Final picture** off or adding `--no-hd-picture` clears both. |
| HD cinematics | `--hd-cinematics` or `--4k-cinematics` | Cycle through Off, 1080p and 2160p. Reconstruct the movie before the game draws its text and other overlays. |
| HD audio | `--hd-audio` | Use the [enhanced mixer](sound.md#optional-hd-audio) for effects, voices, movies and disc music. |
| Pan and level | `--ramp 2` | Smooth abrupt changes to already sounding voices over 2 ms. Starts, stops and game timing are unchanged. |
| Preload CHD | `--preload-chd` | Allow extra startup time and RAM equal to the compressed CHD size to avoid in-game reads of that file. The cap is 1 GiB or an eighth of RAM, whichever is less. GDI and unavailable caches use normal reads. |

With HD audio, preloading either the CHD or textures also adds 33 ms to the queue target to accommodate loading pauses. Leave both preload options off for lower latency. On Windows preloading also reads the player's own code pages at startup. It cannot prevent every pause on a busy machine.

The equivalent switches to override settings from `options.txt` are `--no-textures --no-preload-textures --msaa 0 --no-hd-picture --no-hd-cinematics --no-hd-audio --ramp 0 --no-preload-chd`. Use `last-run.log` to check the renderer, sound device and queue, pack reads and CHD cache.

For comparisons, `--present-shot 4360=window.ppm` captures the back buffer before swap at vertical blank 4,360. F12 also captures that view with HD picture enabled. `--shot 3500=render.ppm` still captures the internal render at request 3,500. Those two counters advance differently. Use `--wait-for-textures` for fixed captures so the first use of every replacement waits for its file. Leave that switch out for ordinary play.

### HD cinematics

The three logos, introduction, ten victories and ten defeats on the US V1.001 disc use 320-pixel-wide Sofdec movies. No movie pack, video encoder or extra media files are needed. The game still chooses the frames, draws the rectangle, controls skipping and plays the sound. Its separate slogan below the smaller Luxoflux picture stays separate. The opening crawl and any encoded black bars are part of the original frames.

Start with **1080p** and a 3× or 4× render scale. **2160p** is a finer sampling option for a high-resolution display. The settings specify the height of the reconstructed movie texture. The internal render scale and the window still limit visible detail. Neither setting recovers detail absent from the source. The filter takes precedence over texture-pack entries made from individual movie frames. It works with or without **Final picture** and **HD audio**.

While the game plays a movie, the [renderer](../katana-recomp/runtime/play/kr_cinema_gl.h) reconstructs the colour from the original luma and chroma, softens weak block edges and limits sharpening near high-contrast text. A small amount of the preceding frame is used only in stable areas. On exit, the log counts movie draws and fresh reconstructions separately because frames repeat. If the shader or its buffers are unavailable the player keeps the regular texture path. Use `--no-hd-cinematics` to override either mode.

#### Checking the movie filter

For the Windows US V1.001 comparison, leave `KR_MAPLE_SCRIPT` unset and use the same disc and replacement pack for three launches. Keep `--no-vsync --mute --unthrottled --frames 15030 --fullscreen --scale 4 --msaa 4 --preload-textures --hd-picture` fixed. Change only the movie setting. Give each run a separate `KR_STATE_HASHES` file and its own capture names, for example `--present-shot 1210=logo.ppm --present-shot 4770=crawl.ppm --present-shot 15020=title.ppm`. Sample 1,733 also checks the text below the Luxoflux movie. Keep captures outside the checkout. Test real-time audio without capture switches because writing large images can interrupt playback.

The following comparison used OpenDemolition `18f4c0c` (standard) and `3704038` (mixed C) before the standalone player. For current results see the [native checks](native.md#verification).

On the RTX 5070 Ti, the standard player matched all 15,029 checkpoints across Off, 1080p and 2160p. The two filtered runs each counted 14,381 movie draws and 6,253 reconstructions. The 14 movie captures changed, while the separate slogan and the title screen stayed identical. Across those 14 views the enhanced modes differed by 0.107 of 255 per channel on average within the 4:3 picture.

Separate test copies called the game's two ending lists after the introduction. In both editions, Off and 1080p matched at all 38,199 checkpoints and all 30,559,846 stereo frames of the 48 kHz mix before device output. The standard and native editions presented 15,355 and 17,752 movie image changes respectively. Those counts also matched the visible source bytes measured in the respective earlier players. Compare each edition to its own baseline.

### Windows comparison

**Earlier mixed C build (`3704038`).** The 2× original and 4× HD runs matched each other at all 4,659 safe points. Each drew 3,824 requests and read back two frames in 4,660 video frames with no dropped or unsupported geometry. With the revised 1,520-image pack, a separate 4,740-frame WASAPI test captured 7,913 stereo callbacks at 48 kHz, one start and zero late drops. That test silenced the game's output before it reached the speakers. An earlier disk-driver run with all 1,532 replacements dropped sound six times.

**Earlier standard build (`18f4c0c`).** The following measurements used the original game libraries and the same display controls. The two builds have different timing. Compare each to its own baseline.

In the `steer` script on the RTX 5070 Ti, the full-screen 4× renderer with 4× MSAA presented 3840 × 2160 with the original aspect ratio. The final pass visibly affects diagonal edges and HUD contours. Comparing the same internal request (3,500) across runs with the pass off and on gave a maximum difference of one code value per channel. Use a window capture for checking the filter. The test pack held 1,532 replacements, about 1,554 MiB including mipmaps. With the whole pack preloaded, none of the 747 replacement draws reported over 4,740 frames had to start with the original. The count includes repeated use of the same image.

For a state check, run the same disc, bindings and `KR_MAPLE_SCRIPT` twice with `--mute --unthrottled --frames 4660`. Give `KR_STATE_HASHES` a different file each time. The original 2× run and the preloaded 4× run with MSAA and final filtering produced byte-identical logs at all 4,659 safe points. Both drew 3,802 requests with two game readbacks and no unsupported or dropped geometry.

With the [soft-light exceptions](#texture-packs) enabled, all eight arena scripts drew matching counts of requests, triangles and batches at the original settings, with the HD preset, and with just its final filter disabled. For the seven other arenas the comparison used frame 4,540. The preloaded pack now has 1,520 active replacements, about 1,553 MiB. Desert's 4,659 safe points still matched the original log.

Three instrumented runs captured the player's own 48 kHz stereo SDL postmix on Windows WASAPI and zeroed it before delivery to the device. The first two recorded 7,910 callbacks each. With the revised pack the third recorded 7,909. All three reported zero late drops. The queue started once, twice and twice respectively. One logged restart was at frame 3,081, during the long loading silence. No new silence lasting 18 ms or more appeared in the captures. These are timing checks on one PC. They do not establish speaker quality or guarantee uninterrupted play.

The SDL disk driver was less consistent on the same 79-second drive. One run of the installed build produced only 74.13 seconds and dropped late sound 23 times. Its repeat with `KR_LOG_SOUND=1` reported zero drops but restarted the queue near 32 seconds. Compare the [headless WAVs](sound.md#optional-hd-audio) to judge the mix separately from device or disk timing.

## Updates

**With a download:** save in the game and quit. Get the new one from the [release page](https://github.com/CodaLilitari/OpenDemolition/releases/latest) and unpack it over the old folder. What is yours is not in it and stays: saves, controls, options and what was chosen in the start window. The whole group needs the same version for the next online match.

The rest of this section is about players that `Setup.pyw` built.

**Upgrading from v0.2.0 through v0.5.0?** Save your progress in the game and quit. Open **Setup.pyw → Check now → Install & play**. Once the update finishes, open **Setup.pyw** in the new source folder to see the new enhancement controls. Keep earlier quick states with the build that created them. Update the whole group before your next online match.

After first launch, open [Setup.pyw](../Setup.pyw) and choose **Check now**. You can also run `python OpenDemolition.pyw --check-updates` on Windows or `python3 OpenDemolition.pyw --check-updates` on Linux. Checking before setup only reports whether a release is available.

**Automatic update checks** are off by default. Turn them on to check GitHub at startup. The launcher skips checks for 24 hours after a successful one. An unsuccessful check still lets you play offline.

**Before updating, save in-game and quit the player.** When an update is available, choose **Install & play** to approve the download and local build. You can also defer. The [downloader](../tools/swd_release.py) rechecks the stable release, exact ZIP name, size and SHA-256 digest supplied by GitHub before extracting. Installing runs build tools from that release. The updater sends no disc image, path or save data to GitHub.

The [updater](../tools/swd_update.py) builds from your image under the data folder, keeps the old installation and copies your controls, options and standard VMU `saves/*.bin`. Quick states can depend on the exact runtime and stay with the old build. Custom texture packs and other extras may need their paths adjusted. New versions live under `versions/vX.Y.Z/player` with their source in the adjacent `source` folder. Your original launcher follows the selected player. For newer launcher features open the launcher in the updated `source` folder. To update an [MCP client](agent.md), point it at the new `source/tools/swd_mcp.py` and restart the server. To go back, choose the previous player folder in **Setup**. Saves in the two folders evolve independently.

**Manual downloads.** Opening a new copy of the launcher can still start the previously selected player. To upgrade with save transfer, use **Check now** and approve **Install & play**. For an independent build, choose a fresh empty player folder under **Player folder**. If you started with v0.1.0, keep its separate save folder and back up your VMU files before moving any progress.

### Release packaging

[GitHub makes a release](../.github/workflows/build.yml) from a branch with its name:

1. Set `VERSION.txt`, write `docs/releases/vX.Y.Z.md`, and push the commit as `release-vX.Y.Z`. A first line `<!-- title: Ready to play -->` in the notes goes on with the title.
2. The tests run on Linux, Windows and macOS. The downloads are made, looked at and started on their systems. If that went well, there is a draft of the release with the three downloads, the source ZIP and `SHA256SUMS.txt`. It does not wait for the tests on Macs, which take longest. Pushing again makes the draft again. A published release is never touched.
3. Try the draft's files with a disc, which GitHub does not have: `python3 -B tools/swd_check_package.py --disc IMAGE DOWNLOAD` plays for a few seconds, and [native.md](native.md#check-the-native-game-with-your-own-disc) has the rest.
4. Publish the draft as the latest release, which sets the tag. Then move main up to the branch.

The [updater](../tools/swd_release.py) reads the latest stable release and nothing else, so it never sees one without its source ZIP. That one is made from a clean recursive checkout with [swd_bundle.py](../tools/swd_bundle.py), by hand like this, with the output folder already created:

```sh
git archive --output=../release/game.tar HEAD
git -C katana-recomp archive --output=../../release/katana.tar HEAD
python -B tools/swd_bundle.py ../release/game.tar ../release/katana.tar ../release/OpenDemolition-v0.8.0-source.zip
```

The ZIP must match `VERSION.txt`. Older installers call the bundle's `katana-recomp/tools/play.py` with the arguments of their release. The ZIP places [a compatibility script](../tools/swd_bundle_play.py) there and preserves the original as `katana_play.py`. For recognized installer commands the adapter supplies the [native libraries](../native/player.csv), [game routines](../port/), [entry point](../native/swd_program.c) and their callback tables. On upgrades from older releases it selects `--standalone`, removes obsolete boot, wait and timing arguments and uses the same single compiler worker as Setup. It leaves current standalone commands and custom override sets alone. The separate reference builder uses a different player name and keeps its boot input. [Bundle tests](../tests/test_swd_bundle.py) cover the older installers. GitHub's automatic source archives omit the toolkit.

For offline automation, see [agent controls and MCP](agent.md).

## Build and run

The default command compiles the C sources without a disc. The [installer](../tools/swd_install.py) uses the same native program, checks your image and prepares controls and saves. Use Python 3.10+, GCC or Clang and [SDL3 development files](https://github.com/libsdl-org/SDL/releases). Choose a scratch folder outside any Git checkout. The setup screen identifies the selected program. If it reports an existing player or the recompiled reference, choose an empty folder to build a new native player.

On Windows use the SDL3 development archive for your compiler and add `--gui` for a player without a console window. On platforms with SDL3 on the pkg-config path, omit `--sdl PATH_TO_SDL3`.

```sh
python -B tools/swd_build.py --scratch ../dc-work/native --sdl PATH_TO_SDL3
PATH_TO/kr_play ../dc-work/game.chd --bindings play/controls.txt --memory ../dc-work/saves --states ../dc-work/states
```

Use the executable path printed by the builder. GDI works with its track files. The `--memory` folder keeps the game’s own VMU saves. Without it, no memory unit is connected. `--bindings play/controls.txt` loads the game-specific keyboard, mouse and gamepad layout.

To build a runner without SDL, use `python -B tools/swd_build.py --headless --scratch ../dc-work/native-tests`. Pass its printed path and your image to [check_native.py](../tools/check_native.py) as shown in the [verification guide](native.md#verification). For custom runs, set `KR_DISC` to a CHD, GDI or prepared track directory and use `KR_CYCLES` to limit the run.

### Recompiled reference

For an explicit local comparison, use another directory. The recompiler needs a verified original US V1.001 executable. Give the builder your CHD, GDI or previously extracted `1ST_READ.BIN`. Generated files are private to the owner. Add `--discard-intermediates` to retain just the player and its SDL library where needed.

```sh
python -B tools/swd_build.py --scratch ../dc-work/reference --reference ../dc-work/game.chd --sdl PATH_TO_SDL3
PATH_TO_REFERENCE/kr_play ../dc-work/game.chd --classic --bindings play/controls.txt --memory ../dc-work/reference-saves --states ../dc-work/reference-states
```

The reference keeps the original program and SDK routines, instruction-based timing and Katana’s baseline services. It has no game-specific Online menu or fresh input reader. Use a separate state folder. The native player cannot switch to this code through `--no-port`.

### From the image

Builds from Katana 7dbe099 on read the disc image itself, music included, and need neither the track folder nor `--cdda`. Give the image instead of the boot file: `PATH_TO/kr_play ../dc-work/game.chd --bindings play/controls.txt --memory ../dc-work/saves`. This is Katana's [player mode](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#player-mode). The program reads `1ST_READ.BIN` from the image and plays only if its SHA-256 is the one the build was made from (`5a2e46e7…efbace0f`). It reads `options.txt` beside itself first, and writes its log to `last-run.log` there. Started with nothing, it looks in `disc.txt`, then for the only image beside it or in a `disc` folder there, and otherwise opens a file dialog. `SWD_INSTANT_FILES` still comes from the environment.

On Linux on 15 December, the [drive script](online.md) played this way from the CHD gave the same `KR_STATE_HASHES` as from the track folder at all 4,699 frames. A GDI made from the same image gave the same sectors and music ([Katana's notes](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/disc-images.md)). On 19 December 2026, the setup launcher built a Windows player from the US V1.001 CHD with Clang, SDL3 3.4.22 and [Katana b5047ea](https://github.com/CodaLilitari/katana-recomp/commit/b5047eaa88b27c0a8d1f27ee75d96c2c8ebed8f9). First launch and relaunch on an RTX 5070 Ti each drew all 187 render requests over 240 muted frames at scale 1. See the [agent checks](agent.md#verified-behavior) for longer runs.

**Historical comparison builds.** These earlier mixed builds used a recompiled executable with individual overrides. They remain useful for library research. The default player includes the C implementations already.

```sh
python -B katana-recomp/tools/play.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --sdl PATH_TO_SDL3 \
    --overrides native/files-us-v1.001.csv --overrides native/seed-us-v1.001.csv --overrides native/pad-us-v1.001.csv \
    --native native/swd_files.c --native native/swd_seed.c --native native/swd_pad.c
SWD_INSTANT_FILES=1 PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN --disc ../dc-work/tracks \
    --cdda ../dc-work/cdda --bindings play/controls.txt
```

For these historical builds, add `--overrides native/backup-us-v1.001.csv --native native/swd_backup.c` for [Katana's native save library](saves.md#the-native-library). The standalone player already has save support.

**Historical file and input trials (December 2026).** `SWD_INSTANT_FILES=1` makes reads [instant](files.md#instant-reads): a level is reached about three seconds sooner. Leave it out and the library keeps the timing of the game's own. `native/swd_pad.c` gives the game the newest controller reading each time instead of one up to seven frames old; [controls.md](controls.md#the-game-acts-on-old-readings) has why that happens and what it changes. `SWD_FRESH_INPUT=0` has it run the game's own code. (Before 21 December it did so unless `SWD_FRESH_INPUT=1` was set.) On Linux this build was run without a display through the logos, the menus and a load of the Desert level (4,400 frames of the `steer` script, 3,579 frames drawn, with instant reads), and ended cleanly. That is all that has been checked of it: nobody has looked at it or played it, the pinned frame comparisons below are the baseline's, and its Windows builds have never been run. Both are in `Downloads\OpenDemolition-play` on Andrei's PC: `kr_play-native.exe` with `play-native.bat` (from OpenDemolition e905e01 and Katana 4469bef), and since 15 December `kr_play-controls.exe` with `play-controls.bat` and `controls.txt` (the seventh build: the controller table and the new input, with `SWD_INSTANT_FILES` and `SWD_FRESH_INPUT` set; from OpenDemolition 421e690 and Katana d7e9cde; the executable's SHA-256 is `400324a5…167fc7cb`). The ninth build, `kr_play-saves.exe` with `play-saves.bat` and `play-saves-two-players.bat`, is the eighth with Katana 3f42a9a: the same settings, and `--memory` pointing at a `saves` folder beside it (SHA-256 `f7f3fd20…8e8d26e9`). Its `check-saves.bat` runs the two scripted starts of [the save check](saves.md#what-the-game-writes) with the baseline's timing; on 15 December they made the same unit as the Linux builds, byte for byte. Nobody has saved by hand with it yet.

## Input

With `--bindings play/controls.txt`:

| To | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Drive | W A S D or the arrow keys; the mouse steers | D-pad or left stick; A accelerates, X brakes |
| Fire the laser, the weapon | Left and right mouse buttons (or Left Ctrl, Left Shift) | Right and left triggers |
| Choose a target, look behind | Mouse wheel (or F), R | B, Y |
| Menus | [Point and click](controls.md#the-menus), or W A S D, Space to accept, Enter for Start | D-pad, A, Start |

Esc pauses a match, goes back in the menus and quits from the first page (in the recompiled game it quits from anywhere), F8 changes between your own view and the split screen online, F10 lets go of the mouse, F11 is full screen, F12 saves the frame and Tab held runs fast. [controls.md](controls.md) has the whole layout, what the game does with each control and the measurements behind the mouse's steering. Every gamepad connected plays, and the window holds the mouse during a match.

**Checked on 15 December 2026, on Linux.** The play build on the native file library (`SWD_INSTANT_FILES=1`, the baseline's seed) was run twice to frame 4,420 without a display:

- **Scripted.** Once with the startup cases' controller script, then Up from frame 4,000, a mouse movement of 300 counts at 4,100 (as the stick positions the input code gives for it) and the right trigger from 4,250 to 4,300.
- **Staged.** Once with the same things staged through SDL as a person would do them: key presses, then the mouse moving and its left button, through `play/controls.txt`.
- **The result.** The frames drawn for render requests 3,250, 3,330, 3,410, 3,490 and 3,560 were identical to the byte, and so were the runs' totals (3,599 requests, 7,050,236 triangles). Those requests are at frames 4,071 to 4,381: before the mouse moved, during the turn and after the shots.
- **The first attempt differed in every frame.** Staged input was counted by the window's own calls and reached the game one frame before the script's. So the whole game ran a frame ahead: the level loaded 3,333,275 cycles sooner, and each numbered render request showed another moment. The opponents were the same (the same bundle mask, `800002c7`, on the trace build). Katana now counts both the same way, and its own test covers it.

This shows that a person's keys and mouse reach the game exactly as a controller script does. Whether the layout feels right needs hands on it.

From power-on the game plays the LucasArts, Activision and Luxoflux logo movies (Start skips them), shows the title screen, and after Start says that no VMU was detected and asks whether to continue with saving disabled. Choose Yes with Left and A to reach the main menu.

With `--memory saves` there is a memory unit, `saves/A1.bin`, made the first time. Then the game offers to create its save instead: Yes (Left, then A) writes it, and at every later start the game loads it and says so. [saves.md](saves.md) has what it writes and how that is checked.

### Texture packs

To use an existing pack, select it directly. For the local PBRify 4× set, the optional [pack preparation tool](../tools/prepare_hd_pack.py) makes a verified copy in a **new** directory. For example, run `python -B tools/prepare_hd_pack.py D:\Games\textures-upscaled D:\Games\textures-tuned`. Select the new folder in Setup. This tool accepts a flat folder of digest-named PNGs and rejects duplicate keys. It leaves every PNG byte intact.

The tool tags three dithered skies and three HUD layers only when their replacement SHA-256 hashes match the inspected versions. The loader reduces low-contrast stipple in `kr-gradient-` images and smooths binary alpha contours in `kr-coverage-` images, in memory. It skips partially transparent images. The radar is `96703e8e0d9ee80d` and the Desert sky is `c6bf7853a26c6f27`. Other packs can use those prefixes by choice. Leave fonts and fine detail untagged.

The tool also appends `.off` to the copied filenames of twelve exact replacements for small soft lights. Their gradients had become hard discs or rings. The game then uses its original light textures, with **1,520** of the **1,532** replacement images active. Remove the extra suffix to try an individual upscale again. A different PNG for the same texture remains active.

The `cloudcity` script shows why. Run with `--shot 3710=internal.ppm --probe 314,69 --present-shot 4540=window.ppm` in a fresh capture folder. The translucent draw above the sky uses `32x32-a11ac5733d5c9810.png`. In the 3840 × 2160 presentation, count pixels in the rectangle from (1800, 48) inclusive to (2024, 388) exclusive where all three channels exceed 214. The original had 1,563 such pixels. The upscale had 9,764 with the final filter and 9,693 without it. Keeping that one original light texture brought the count to 1,648. Coda selected the other eleven exceptions by inspecting their original and upscaled textures side by side.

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

For the current release, see the [native comparison](native.md#verification) and the [full Droid Hunt and VMU reload](saves.md#saving-after-a-match). The following results describe earlier versions.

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

- **OpenGL memory.** During Windows testing on a GeForce RTX 5070 Ti, the driver sometimes refused a small vertex buffer, including in a standalone graphics test. The player now checks that it can upload a triangle before drawing the first frame. If `last-run.log` reports a vertex buffer error `0x505`, close other graphics applications and try again with one player window. Lower the scale and MSAA if a larger frame runs out of memory.

- **Ears on the sound.** Effects, movie soundtracks, voice streams and the music are [mixed](sound.md) and played through SDL3 (`--mute` to switch off). The [Windows comparison](#windows-comparison) exercised device timing. A listening test through speakers is still needed. Please include the two [sound queue lines](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#sound) at start and exit with what you hear.
- **Long-term progress.** One complete [Droid Hunt and reload](saves.md#saving-after-a-match) verified the hunt counter. A full tournament and unlocks still need play testing.
- **Long Windows sessions.** Earlier [Windows checks](agent.md#verified-behavior) reached all eight arenas. Multi-hour play and reconnecting physical controllers still need testing.
- **Per-pixel sorting of translucent polygons**, modifier volumes and the other [renderer differences](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#the-gpu-renderer).
- **Widescreen** has been [looked at in all eight arenas](#widescreen), with one to four views and in shapes from 16:10 to 32:9, but nobody has played with it.
- **People.** [Two](controls.md#two-players) to [four players](controls.md#three-and-four-players) are in, and so is [vibration](controls.md#vibration). Only scripts have played with them so far.
- **Hands on the controls.** [Keyboard, mouse and gamepad](controls.md) reach the game as tested above, but nobody has played with them, and no real gamepad has been connected to any build.
- **Hands-on matches.** The [scripted tests](native.md#verification) cover more than the opening of a match. Extended play by people on separate PCs still needs checking.
