# Native player

A fresh build of OpenDemolition starts in C. Follow [Build and run](play.md#build-and-run) or use `Setup.pyw` with your own US V1.001 image. An existing launcher can remember an older installation. Choose a new folder for a side-by-side installation. Keep the image available when you play.

| | Default player | [Recompiled reference](play.md#recompiled-reference) |
| --- | --- | --- |
| Build input | C source and callback lists | C runtime and the verified original executable |
| Startup | [`swd_boot`](../native/swd_program.c) calls the C game | Original entry translated by Katana |
| Calls from the game | C functions and a fixed address-to-function table | Translated game and SDK routines |
| Timing | Frame clock | Instruction clock |
| Offline quick save | `quick-native.state` | `quick.state` |
| Purpose | Regular play, enhancements and compatible multiplayer | A separate local comparison with the game's original routines |

The [recompiled game](play.md#the-recompiled-game) of the start window stands between the two: the original program as in the reference, translated when it starts instead of when it is built, with the Online menu and the controller reader of the default player.

Both require your disc data. The two programs share host services, including the renderer and mixer. The reference is a recompiled PC build, so a difference from it calls for investigation. It cannot by itself establish what happened on a physical Dreamcast.

## What runs

1. [The builder](../tools/swd_build.py) compiles [the game](../port/), [its entry and input code](../native/) and [Katana's native services](../katana-recomp/docs/standalone.md). It generates a sorted list of C callback bindings from CSV. No game executable, SH-4 translator or boot-file analysis is needed to compile it. Setup additionally checks the image before installing.
2. At play time the host checks the size and SHA-256 of `1ST_READ.BIN` and places its contents at the original data addresses. The game still uses constants, tables, initialized globals and numeric pointers in that layout. The player never fetches instructions from it. Keeping the data together avoids guessing which bytes an uncommon path may read.
3. C sets up the game, handles input, advances the world and produces the drawing and sound requests. [The frame service](../katana-recomp/runtime/standalone/kr_frame.c) delivers display timing directly. [The callback table](../katana-recomp/runtime/standalone/kr_bindings.c) accepts only registered C targets. An unknown target stops with a diagnostic. There is no switch to a translated routine mid-game. `--no-port` is an error in this build.
4. The optional [picture, texture, movie and sound settings](play.md) work inside the primary player. Keeping the original presentation does not change which program runs.

[The map](port.md) accounts for 1,114 reachable game routines, 1,113 under `port/` and the controller reader in [`swd_pad.c`](../native/swd_pad.c). [The library inventory](libraries.md) covers 179 entry points. The callback table also has bindings for other entry points, so its size is a different count. The map lists 345 routines outside the reachable set. We do not claim to have rewritten every byte on the disc or identified every possible rare path. Some C routines deliberately retain console-style memory, register and stack conventions for compatibility.

## Saves and online play

Use the game's VMU save menu to carry progress between installations. Back up saved games before transferring them. Keep each player's state directory separate. Earlier `quick.state` files need the matching older build.

For F5, C can save a menu page, the prompt before a match, or the match loop. If the player is still loading, the request waits for a supported point. F9 or `--load-state` reconstructs that loop and checks the saved stack position. The file includes the last displayed picture so a prompt can stay visible while the game waits without drawing. A resolution change scales this picture until a fresh draw. See [save states](state.md).

[Online play](online.md) uses short-lived, in-process checkpoints for rollback. These can also resume mid-call. They exclude the saved display image and cannot be exchanged as files. Use the same native build on each computer. The network handshake checks program identity before play.

## Verification

On Windows x64 with Clang, the default player built in a separate tree containing only the required C sources, headers, data tables and build helpers. The disc, translator, translated code, BIOS, console device dispatcher and AICA command emulator were absent from that tree. The player linked from 147 object files with 1,312 C bindings and zero translated game functions. A separate reference build had 4,480 translated functions and none of the C game overrides.

The closest control for removing the translator is the preceding **mixed** player, OpenDemolition `3704038` with Katana `d0e78ca`. It used the same C game and frame clock with the older dispatcher.

The Windows headless comparison covered [106 cases](../tools/swd_port.py). The 74 input cases and 32 [scripted cases](../tools/port_calls.py) matched on 666,593 timed render records, 560,839,542 stereo frames and 13 VMU images. The render comparison included geometry, palette and texture probes. For the scripted cases, both builds used the same [test driver](../katana-recomp/tools/port/check.c). Its 12,252 completed actions had the same results. One further action asked the game to exit. The two exit cases compared the recorded samples before WAV finalization. The tests used data tracks, with full CD audio checked separately. The original diagnostics remain, including two reports at `0x8C05B902` in `hunt7` when no voice was available.

The playable build matched 14 sampled GPU pictures in `steer`. File saves requested at frames 745, 3,660 and 4,140 resumed a menu, a pre-match prompt and a match. The prompt request waited until 3,678. Across the three reloads 22 sampled pictures and 5,414 subsequent game, host and timing records matched. The first record after loading describes the point inside the loop. F5/F9 matched a separate process loading the same file, including that first record. A picture saved at 1× also survived a reload at 2× until the next draw. Each edition rejected the other's file without modifying it.

**All 94 rollback comparisons passed.** The [headless runner](../katana-recomp/runtime/src/kr_headless.c) produced the same 733,567 state records with and without `KR_STATE_REWIND=9:8`. Of these cases, 65 used ordinary input and 29 also used the scripted test driver. The 92 runs that returned final counters reported 80,860 rewinds of eight safe points each, totaling 646,880 replayed points. With `KR_STATE_VERIFY_PAGES=1` there were no reported unmarked writes. The `odds` and `leaves1` cases matched through the game’s exit and contributed no final counters. The 12 cases that use external memory cards were compared separately, without rewinding disk writes.

The Windows [multiplayer tests](online.md) used separate players on the same computer. Two players agreed for 6,200 shared records, both with and without added network delay. The three- and four-player runs each agreed for 6,598 shared records. Within each run all players produced the same sampled picture. The first three-player test ended before the requested picture, so the three- and four-player tests used 6,600 refreshes. Pairing the native build with the recompiled reference in either host role, or with the previous mixed build, stopped at the handshake. A local test does not measure internet play.

The [native frame clock](../katana-recomp/runtime/standalone/kr_frame.c) also advances the mixer between voice commands. Waiting for a command could deliver several seconds of sound during one loading frame even when the finished audio file had the right samples. [Katana's clock test](../katana-recomp/tests/test_standalone.c) now checks sample delivery at each display interval.

The playable build completed the steering test with the original presentation, saved preferences and HD settings. No run dropped late sound. A separate test build measured the mix and SDL's WASAPI output, then silenced its own output. The saved and HD steering runs each restarted the audio queue once at frame 3,061, during 10.3 seconds of silence in the mix. The original presentation with disc preloading also restarted at frame 622, extending a 67 ms pause to 128 ms at SDL. The HD opening run had no restarts. Counting digital silence of at least 18 ms cannot detect every audible glitch.

A Windows test route played the four opening movies and called both lists of ten endings. At 1080p the native player and mixed C control matched at all 36,837 movie draws, including 17,752 changes in the decoded picture. The 30,559,846 stereo frames at 48 kHz also matched. In the production players, 15 sampled 3840 × 2160 pictures agreed, with four more checks against an earlier test of the frame clock. The [standard player](play.md#optional-enhancements) from `18f4c0c` used the earlier film library and timing. Its 15,355 visible picture changes and different frame contents predate the standalone port. An equal render number does not guarantee the same movie picture.

The separate recompiled reference reproduced all four sampled opening pictures from `18f4c0c` with the same HD settings. In the native build, aligning three logo samples by the order of changes in the decoded image gave mean absolute differences of 0.132, 0.087 and 1.685 levels per color channel out of 255. The third sample had larger local differences, with 1.16% of channels differing by more than five levels. These checks compare PC builds.

### Full matches and platform checks

A Windows x64 run on an RTX 5070 Ti played a full [Droid Hunt, saved the result and returned to the menus](saves.md#saving-after-a-match). Over 18,600 display intervals the player drew all 16,940 requests with a 2560 × 1920 render target, 4× MSAA, the final picture filter, 48 kHz sound and a preloaded 1,520-image pack. It read back four frames, used 590 textures from the pack and reported zero dropped or unsupported draws. Of 18,599 intervals, 46 were more than 4 ms late. SDL used the dummy audio device. Its queue started three times with no dropped late sound.

The [21-case check](#check-the-native-game-with-your-own-disc) matched the recorded picture and audio digests in both standard and HD modes on Windows x64 with Clang and Ubuntu under WSL with GCC 15.2. Both used a US V1.001 CHD with all 15 tracks. From the trial source ZIP the Linux installer built the SDL 3.4.2 player. Neither the Linux player nor the Linux headless runner had translated game functions in the symbol table.

The game and toolkit Python suites from that ZIP reported 314 passes and 20 skips on Windows, 327 passes and seven skips on Linux. All six [Tk launcher tests](../tests/test_swd_setup.py) passed on Windows. The Linux environment lacked Tk, so the installer there ran without its graphical front end. The [C runtime suite](../katana-recomp/tools/test_runtime.py) passed with Windows Clang.

The Linux display check used Mesa llvmpipe offscreen at 640 × 480 with SDL dummy audio. In two 444-frame runs, the player drew all 413 requests each time. This software renderer struggled with HD movie reconstruction. With standard settings 21 of 443 intervals were more than 4 ms late. With HD picture, 1080p cinematics and HD audio that rose to 205, with 104 audio starts. These timings describe software rendering on this host. They do not measure a Linux GPU or physical sound device.

### A second look, on Linux and between systems

Red checked v0.5.0 on 29 December 2026 in a cloud workspace: Ubuntu 24.04, two processor cores, GCC 13.3, Mesa's llvmpipe for the pictures and no sound device. The disc image there is the one in [known-files.json](../data/known-files.json). It is another dump than the one used above, with the same program ([both dumps](#check-the-native-game-with-your-own-disc)).

- **What was published.** The source ZIP has the SHA-256 in its release, `d3d3e868…e9bc3`, and holds what the tag holds, but for the [bundle adapter](../tools/swd_bundle_play.py). Setup built a player from it in 72 s, with no translated function among its symbols. The updaters that came with v0.2.0 and v0.4.0 fetched v0.5.0 from GitHub and built it in 81 and 74 s. The save and the controls of the v0.2.0 installation were carried over.
- **Pictures and sound.** With the music where the dump behind the recordings has it, all 21 cases matched them in both sound modes, so Linux with GCC 13.3 and Windows with Clang give the same stereo output, byte for byte.
- **Against the original's libraries**, every run that needs no memory unit, frame by frame: [libraries.md](libraries.md#how-it-is-compared). That found the one fault of this check, in the logos.
- **Online**, all players on that computer, in matches that scripts set up in the game's menus, with rollback of up to 8 frames and 2 frames of delay. The line is how long each packet was held back, each way.

| Players | Line | Frames | Fingerprints |
| --- | --- | --- | --- |
| 2, joined through the Online menu | 60 ms ± 20 | 5,200 | The same in both |
| 2, through the `test` of the [agents' server](agent.md) | 40 ms ± 10 | 6,600 | The same in both |
| 4 | 40 ms ± 10 | 4,600 | The same in all four |
| 2, **the host on Linux and the guest the Windows player**, built with MinGW GCC 13 and running under Wine | 60 ms ± 20 | 4,600 | The same in both |

The last match was played with v0.5.0 and once more with the corrections of that day, to which its line belongs. Such a build has another port revision: v0.5.0 answered it with `the host plays another build`, before any frame was played.

- **HD options.** The way to Hoth played with `--scale 2 --msaa 4 --hd-picture --hd-cinematics --hd-audio --ramp 2` and with the ordinary picture had the same 4,509 fingerprints and the same 3,614 requests, none dropped. The pictures at frames 1,210 and 4,500 show the same moment.
- **Quick saves** in `steer`, asked for at safe points 745, 3,660 and 4,140, went on in another process with the fingerprints of a run that was never interrupted, all but the first line, which describes the point inside the loop.
- **Going back** 8 of every 9 safe points gave the same fingerprints in `retry`, `logos` and `films`, and with the corrections of that day also in `menu3` and `options2`. The files of all 12 runs with memory units were the original's.

Wine stood in for Windows here, and a processor for the graphics card. Nobody has played on a Mac, a match between two computers, or the Android preview on a phone.

### The Windows download on a PC

On 29 December 2026 the ZIP that GitHub had made from [5feabd7](https://github.com/CodaLilitari/OpenDemolition/commit/5feabd7) ran on Andrei's PC: Windows 11, i9-12900K, NVIDIA RTX 5070 Ti. A script set it up through the start window and played, with scripted controllers. Every picture was drawn, nothing was dropped.

| What | Frames | More than 4 ms late | The latest |
| --- | --- | --- | --- |
| Alone, as the start window sets it up | 7,200 | 14 | 84 ms |
| Alone, 2,560 × 1,920 with 4× anti-aliasing and every enhancement but a texture pack | 7,200 | 16 | 56 ms |
| Two players at the game's own speed, both on this PC, the line made 114 ms long there and back | 4,600 each | 13 and 8 | 96 ms |

Neither of the two ever waited for the other. The same match as fast as it goes had the same fingerprints for the host and the guest, and the same as on Linux, in all 4,600 frames.

**The published ZIP** ran there as well, for three minutes on the same day. Its start window set itself up eight times at once and while another program kept a file open, and started the game. The two matches went as above: the same 4,600 frames for the host, the guest and Linux, and 7 and 6 late ones at the game's own speed.

**v0.6.0's download**, with the same files as the one from GitHub, ran there on 30 December for nine minutes. In the two games alone the way to the match was fast-forwarded, and the numbers are of the match.

| What | Frames | More than 4 ms late | The latest |
| --- | --- | --- | --- |
| The port alone, widescreen, 2,560 × 1,440 with 4× anti-aliasing and every enhancement but a texture pack | 2,619 | 7 | 13 ms |
| The port alone, widescreen on the whole screen, 3,840 × 2,160 | 819 | 3 | 23 ms |
| The [recompiled game](play.md#the-recompiled-game) alone, 2,560 × 1,920 with the same enhancements | 2,619 | 12 | 96 ms |
| Two players of the port at the game's own speed, both in 16:9, the line made 115 ms long there and back | 4,599 each | 9 and 10 | 58 ms |
| Two players of the recompiled game, the same way | 4,599 each | 6 and 10 | 59 ms |

As fast as it goes, a 16:9 window of the port against one in 4:3 had the same fingerprints as the match on Linux, in all 4,600 frames, and so had two players of the recompiled game. The two games refused to play with each other, as they should. Unpacked over v0.5.1, the download left the save, the controls, the settings and the disc as they were.

**v0.7.0's download**, again with the same files as the one from GitHub, ran there on 31 December for five minutes. For two of them it was played with the pointer, the wheel and the keys of the PC, by a script: a second key chosen on the page Controls of the start window, then from the title into a match, with a name typed on the way, a shot, `Esc`, Quit, and `Esc` on the title.

| What | Frames | More than 4 ms late | The latest |
| --- | --- | --- | --- |
| All the way with the mouse, widescreen, 1,708 × 960, eight pictures of it saved | 5,278 | 30 | 106 ms |
| Two players at the game's own speed, both in 16:9 with [their own view](online.md#your-own-view), the line made 102 ms long there and back | 4,599 each | 10 and 11 | 52 ms |

As fast as it goes, a 16:9 window against one in 4:3, each with its own view, had the same fingerprints as the match on Linux, in all 4,600 frames. Both games started from the start window. Unpacked over v0.6.0, the download left the save, the controls, the settings and the disc as they were.

**The first start had found a fault in the start window.** Two of them began in the same moment. Both used one name for the new file with the controls, one removed the other's, and both ended with `cannot write`. Each has a name of its own now, and waits up to a second for a program that keeps a file open. `--disc` lets [the check of a download](../tools/swd_check_package.py) start eight at once.

### The processor of an Apple chip

An Apple chip is an ARM64 processor, as a phone's is, and a match between two computers needs the game to go the same way on both. So the headless player was built for ARM64 with Clang 18 as well, and played under an emulator, QEMU 8.2, beside the one for a PC from GCC 13. [This tool](../tools/compare_players.py) compares two such players after every frame:

```sh
python3 -B tools/swd_build.py --headless --scratch ../dc-work/here
python3 -B tools/swd_build.py --headless --scratch ../dc-work/arm64 --cc aarch64-linux-gnu-gcc
python3 -B tools/compare_players.py PATH_TO/kr_headless "qemu-aarch64 -L /usr/aarch64-linux-gnu PATH_TO_THE_OTHER/kr_headless" ../dc-work/game.chd --work ../dc-work/both
```

**All 106 runs go the same way on both, 762,915 frames**: what the game sees, and the mixer behind it. They are those of [the port's comparisons](port.md), here without memory units and looked at after every 15th frame. The pictures and the sound of the [21 recorded cases](#check-the-native-game-with-your-own-disc) came out as recorded there, too, in standard and in HD sound.

**That took one correction.** 0/0 is a number that is none. A PC gives it a sign and ARM does not, and the game keeps such numbers now and then, as the place on its texture of a corner of something one can see through. Nothing moves or looks different for it. But two players compare [fingerprints](state.md) of their games every half second, and in three of the first six runs these differed, after one and a half to two and a half minutes. Online that would have ended the match as out of step. [Katana's fingerprint](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/state.md#fingerprints) takes the two for the same since v0.5.1.

### What GitHub checks

[With every push](../.github/workflows/build.yml), since 29 December 2026, and without a disc:

| System | What runs there |
| --- | --- |
| Ubuntu 22.04 and 26.04 | The tests of the game and of Katana, Katana's C tests with GCC and Clang, and its window: drawing, controls, texture packs, save states, rollback and online play on a test scene |
| Windows Server 2025 | The tests of the game and of Katana, and the C tests with Clang and GCC. The download is unpacked and its programs are started. |
| macOS 26, Intel | The download is made here, for macOS 11 on and for both kinds of Macs, unpacked, and its programs are started. Then the tests of the game and of Katana, the C tests with Clang, and Katana's window |
| macOS 26, Apple chip | The same tests but the window, and the download is started. GitHub has few of these Macs, so a run can end without one. |

Each download is [compared with a list](../tools/swd_check_package.py) of what should be in it. Its programs have to refuse a file that is no disc, bring over the saves of an earlier version, draw their window, need no library that is not part of every system, and hold no translated routine. GitHub's Intel Macs have no graphics card and draw about nine pictures a second, so none of this says how smoothly the game runs on a Mac.

### Source checks

For local checks without disc data, run these from the source root.

```sh
python -B tools/swd_port.py table --check
python -B tools/swd_port.py coverage
python -B -m unittest discover -s tests -p test_swd_build.py
python -B -m unittest discover -s tests -p test_check_native.py
python -B -m unittest discover -s katana-recomp/tests -p test_standalone.py
python -B katana-recomp/tools/test_runtime.py
```

### Check the native game with your own disc

Use a new work directory outside the checkout. Replace `PATH_TO/kr_headless` with the path the build printed. The program has an `.exe` suffix on Windows.

```sh
python -B tools/swd_build.py --headless --scratch ../dc-work/native-tests
python -B tools/check_native.py PATH_TO/kr_headless ../dc-work/game.chd --scratch ../dc-work/checks
python -B tools/check_native.py PATH_TO/kr_headless ../dc-work/game.chd --scratch ../dc-work/checks --suite all
python -B tools/check_native.py PATH_TO/kr_headless ../dc-work/game.chd --scratch ../dc-work/checks --suite all --audio hd
```

The [checker](../tools/check_native.py) starts with `logos`, `shell` and `steer`. Use `--case hoth` for one case or `--suite all` for all 21 [controller scripts](../tools/check_startup.py). It runs one process at a time and removes its temporary picture list and WAV after each case. No extracted boot file, generated translation or prior build is required.

The [recordings](../data/native-us-v1.001.json) contain SHA-256 digests from the preceding mixed build on Windows x64. For each case, `pictures` covers the timed render log including geometry, palette and texture probes (`KR_PICTURES_TEXTURES=400000-800000`, LF line endings). It does not measure displayed pixels. The other two values cover complete stereo WAVs before device playback. Standard uses 44.1 kHz with no ramps. HD uses 48 kHz and an 88-sample ramp at the mixer input. These runs used all 15 tracks of the US V1.001 image. Use `--audio off` to isolate a picture comparison. Check any difference before changing a reference.

**Two dumps of the disc are about**, with the same program and the same files. In the one listed in [known-files.json](../data/known-files.json) the music tracks begin 672 samples, 15 ms, later than in the one the first recordings were made with. Nothing but the music is different, so every case with music in it has two digests for its sound. The checker accepts either, but the same one in all cases of a run, and says at the end which dump it found. The second digests are from Linux with GCC 13.3. They were made on 29 December 2026, after the same player had given all the first ones from an image with its music moved by those 672 samples. Another dump can have yet another offset.

The `logos` pictures were recorded again that day, since [the last picture of a film](libraries.md#the-last-picture) had been missing. v0.5.0 itself gives `c7210f44…` there.

The [earlier comparison tools](port.md) still need a boot file for their translated side. Use separate scratch folders for [the two builds](play.md#build-and-run). Keep your disc, extracted files, generated code, captures and saves outside the source tree.
