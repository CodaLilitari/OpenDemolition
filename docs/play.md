# Play it in a window

Since 14 December 2026 the game runs live: Katana's [play front end](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md) draws every frame on the GPU, plays the game's [sound](sound.md), takes the [keyboard, the mouse and gamepads](controls.md) and holds 60 frames per second. With `--memory FOLDER` it [saves](saves.md) to a memory unit kept in that folder. Most of what has been checked was on Linux with a software OpenGL driver, and nobody has played a whole match. Treat it as a first playable build for finding what is wrong, not as a finished port.

Everything is built from your own US V1.001 disc. Keep the boot file, the tracks, the generated code and the executable outside the checkout, and do not share the executable: it contains the game's translated code.

## Build and run

You need the boot file and tracks from [Build once](startup.md#build-once), Python 3.10+, GCC or Clang, and [SDL3](https://github.com/libsdl-org/SDL/releases) development files (see [Katana's notes for each platform](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#build-and-run)).

```sh
python -B katana-recomp/tools/play.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --sdl PATH_TO_SDL3
PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN --disc ../dc-work/tracks --cdda ../dc-work/cdda --bindings play/controls.txt \
    --memory ../dc-work/saves
```

`--memory` is the folder for the [memory unit](saves.md) the game saves to; leave it out and the game finds none. `--bindings play/controls.txt` is the [keyboard, mouse and gamepad layout](controls.md) made for this game; leave it out for Katana's built-in one, which has no mouse. `--cdda` is where the disc's eleven music tracks are, [exported once](sound.md#make-a-render) with `dcdisc.py audio`. Leave it out and the game plays without music. `--ramp 2` softens the clicks of sudden level and pan changes; it is [an experiment](sound.md#the-ramp-experiment) and off by default.

Omit `--sdl` where `pkg-config` knows SDL3. Add `--scale 3` or `--fullscreen` to taste; the default draws at 1280 × 960.

**On the native file library.** The same build with the game's file library replaced by [Katana's native one](files.md):

```sh
python -B katana-recomp/tools/play.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --sdl PATH_TO_SDL3 \
    --overrides native/files-us-v1.001.csv --overrides native/seed-us-v1.001.csv --overrides native/pad-us-v1.001.csv \
    --native native/swd_files.c --native native/swd_seed.c --native native/swd_pad.c
SWD_INSTANT_FILES=1 SWD_FRESH_INPUT=1 PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN --disc ../dc-work/tracks \
    --cdda ../dc-work/cdda --bindings play/controls.txt
```

Add `--overrides native/backup-us-v1.001.csv --native native/swd_backup.c` for [Katana's native save library](saves.md#the-native-library) as well; with `--memory` it saves to the same units, byte for byte as the game's own library would. No Windows build has it yet.

`SWD_INSTANT_FILES=1` makes reads [instant](files.md#instant-reads): a level is reached about three seconds sooner. Leave it out and the library keeps the timing of the game's own. `SWD_FRESH_INPUT=1` gives the game the newest controller reading each time instead of one up to seven frames old; [controls.md](controls.md#the-game-acts-on-old-readings) has why that happens and what it changes. Without it `native/swd_pad.c` runs the game's own code. On Linux this build was run without a display through the logos, the menus and a load of the Desert level (4,400 frames of the `steer` script, 3,579 frames drawn, with instant reads), and ended cleanly. That is all that has been checked of it: nobody has looked at it or played it, the pinned frame comparisons below are the baseline's, and its Windows builds have never been run. Both are in `Downloads\OpenDemolition-play` on Andrei's PC: `kr_play-native.exe` with `play-native.bat` (from OpenDemolition e905e01 and Katana 4469bef), and since 15 December `kr_play-controls.exe` with `play-controls.bat` and `controls.txt` (the seventh build: the controller table and the new input, with `SWD_INSTANT_FILES` and `SWD_FRESH_INPUT` set; from OpenDemolition 421e690 and Katana d7e9cde; the executable's SHA-256 is `400324a5…167fc7cb`). The ninth build, `kr_play-saves.exe` with `play-saves.bat` and `play-saves-two-players.bat`, is the eighth with Katana 3f42a9a: the same settings, and `--memory` pointing at a `saves` folder beside it (SHA-256 `f7f3fd20…8e8d26e9`). Its `check-saves.bat` runs the two scripted starts of [the save check](saves.md#what-the-game-writes) with the baseline's timing; on 15 December they made the same unit as the Linux builds, byte for byte. Nobody has saved by hand with it yet.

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
- **Windows beyond a first run.** Coda ran the MinGW build on Windows on 14 December (NVIDIA RTX 5070 Ti, driver 621.47, OpenGL 3.3): 600 paced frames, every render request drawn, and four captures within 8/255 of the CPU preview for 98.7% to 100% of pixels. A whole match, a controller and long sessions are untested there.
- **Per-pixel sorting of translucent polygons**, modifier volumes and the other [renderer differences](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#the-gpu-renderer).
- **Three and four players** have not been tried, though Katana now gives the game four controllers; [two players](controls.md#two-players) have. Vibration and widescreen are not done either.
- **Hands on the controls.** [Keyboard, mouse and gamepad](controls.md) reach the game as tested above, but nobody has played with them, and no real gamepad has been connected to any build.
- **Play itself.** The checks stop a few seconds into each arena. Whether a whole match plays correctly is the next thing to find out by playing.
