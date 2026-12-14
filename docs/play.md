# Play it in a window

Since 14 December 2026 the game runs live: Katana's [play front end](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md) draws every frame on the GPU, reads the keyboard or a controller and holds 60 frames per second. **It is silent**, saves do not work, and it has been measured only on Linux with a software OpenGL driver so far. Treat it as a first playable build for finding what is wrong, not as a finished port.

Everything is built from your own US V1.001 disc. Keep the boot file, the tracks, the generated code and the executable outside the checkout, and do not share the executable: it contains the game's translated code.

## Build and run

You need the boot file and tracks from [Build once](startup.md#build-once), Python 3.10+, GCC or Clang, and [SDL3](https://github.com/libsdl-org/SDL/releases) development files (see [Katana's notes for each platform](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#build-and-run)).

```sh
python -B katana-recomp/tools/play.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --sdl PATH_TO_SDL3
PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN --disc ../dc-work/tracks --cdda ../dc-work/cdda
```

`--cdda` is where the disc's eleven music tracks are, [exported once](sound.md#make-a-render) with `dcdisc.py audio`. Leave it out and the game plays without music. `--ramp 2` softens the clicks of sudden level and pan changes; it is [an experiment](sound.md#the-ramp-experiment) and off by default.

Omit `--sdl` where `pkg-config` knows SDL3. Add `--scale 3` or `--fullscreen` to taste; the default draws at 1280 × 960.

**On the native file library.** The same build with the game's file library replaced by [Katana's native one](files.md):

```sh
python -B katana-recomp/tools/play.py ../dc-work/boot/1ST_READ.BIN --scratch ../dc-work/builds --sdl PATH_TO_SDL3 \
    --overrides native/files-us-v1.001.csv --overrides native/seed-us-v1.001.csv \
    --native native/swd_files.c --native native/swd_seed.c
SWD_INSTANT_FILES=1 PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN --disc ../dc-work/tracks --cdda ../dc-work/cdda
```

`SWD_INSTANT_FILES=1` makes reads [instant](files.md#instant-reads): a level is reached about three seconds sooner. Leave it out and the library keeps the timing of the game's own. On Linux this build was run without a display through the logos, the menus and a load of the Desert level (4,400 frames of the `steer` script, 3,579 frames drawn, with instant reads), and ended cleanly. That is all that has been checked of it: nobody has looked at it or played it, the pinned frame comparisons below are the baseline's, and its Windows build (`kr_play-native.exe` and `play-native.bat` in `Downloads\OpenDemolition-play` on Andrei's PC, from OpenDemolition e905e01 and Katana 4469bef) has never been run.

| You press | The game sees |
| --- | --- |
| Arrow keys or W A S D | D-pad: menu selection, and in a level Up accelerates and Left and Right steer |
| J or Space | A: accept |
| K, U, I | B, X, Y |
| Q, E | Left and right triggers |
| Enter | Start: begin, pause and resume |
| A game controller | The same buttons by position, with the left stick and triggers |
| Tab (hold), F11, F12, Esc | Fast forward, full screen, save the frame, quit |

What each button does in a level beyond driving has not been mapped here yet; the buttons do what they do on the console.

From power-on the game plays the LucasArts, Activision and Luxoflux logo movies (Start skips them), shows the title screen, and after Start says that no VMU was detected and asks whether to continue with saving disabled. Choose Yes with Left and A to reach the main menu.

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
- **Saving.** There is no memory unit, so the game runs with defaults.
- **Windows beyond a first run.** Coda ran the MinGW build on Windows on 14 December (NVIDIA RTX 5070 Ti, driver 621.47, OpenGL 3.3): 600 paced frames, every render request drawn, and four captures within 8/255 of the CPU preview for 98.7% to 100% of pixels. A whole match, a controller and long sessions are untested there.
- **Per-pixel sorting of translucent polygons**, modifier volumes and the other [renderer differences](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#the-gpu-renderer).
- **A second controller**, rebinding, mouse aim, widescreen.
- **Play itself.** The checks stop a few seconds into each arena. Whether a whole match plays correctly is the next thing to find out by playing.
