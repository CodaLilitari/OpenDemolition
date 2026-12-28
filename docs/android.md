# Android ARM64 preview

This local Android build packages the [native C player](native.md#what-runs) for offline play. Windows and Linux remain the supported platforms in [v0.5.0](play.md). A physical phone or tablet still needs to pass the checks below.

## Try it

Use a 64-bit Arm device with Android 9 or later and OpenGL ES 3.0. Keep a **local, seekable US V1.001 CHD** of your own Dreamcast disc on the device. The app does not include game data. It has no network or broad storage permissions. Android uses the [system document picker](https://developer.android.com/guide/topics/providers/document-provider) to grant read access to the selected file.

1. Install your locally built `OpenDemolition-android-arm64-debug.apk` and open **OpenDemolition**.
2. For a quick hardware check, tap **Run startup check** and select the CHD. Let the opening run to the end of the check. It returns to the launcher after 444 game frames, about eight seconds at full speed. It opens no memory card.
3. Read the [scene and audio counters](#reading-the-startup-check).
4. Tap **Play** or **Choose CHD and play**. You can switch images with **Choose another CHD**. Providers that support a persistent grant let the launcher reopen the file on the next visit. If you move it, choose it again.

The launcher checks that the selected file can seek and has a CHD header. The [player](../katana-recomp/runtime/play/kr_play.c) checks the disc and the expected boot file against the [US V1.001 identity](../data/known-files.json). Cloud streams, GDI track sets and folders are outside this preview. The app reads the CHD in place without making a private copy.

### Reading the startup check

For this disc the opening should report **413 of 413 scenes drawn**, zero dropped and zero unsupported. The remaining game frames do not request a new scene. Check the picture and listen while it runs.

- **Audio opened** shows the mix rate. Expect 44,100 Hz by default and 48,000 Hz with enhanced audio.
- **Audio starts** includes the first buffer. One is ideal. Each additional start means the player found an empty queue and added a short silence.
- **Late drops** counts the times the player discarded an overfull audio queue. Aim for zero.

If you hear gaps, repeat with all enhancements off, then try one setting at a time. The counters help identify a stall but cannot confirm what came out of the speakers.

## Play and save

| Action | Touch |
| --- | --- |
| Move through menus or steer | Direction pad, including diagonals |
| Confirm or accelerate | A |
| Brake | X |
| Go back or select a target | B |
| Look behind | Y |
| Fire the laser | R |
| Use the current weapon | L |
| Start or pause | START |

Combine buttons by holding more than one finger down. A physical SDL gamepad can use its own left stick and triggers. Turn touch controls off in the launcher if you prefer a clear screen. See the [control notes](controls.md) for the game’s input behavior.

Use the game’s save option before leaving. The default memory card is `saves/A1.bin` under [app-private storage](https://wiki.libsdl.org/SDL3/SDL_GetAndroidInternalStoragePath). Clearing app data or uninstalling removes it. The launcher has no cloud sync or save export. Keep the same local signing key for upgrades.

The conservative settings use 640 × 480 and the original mix. You can independently enable 1280 × 960 rendering, final-picture filtering, the enhanced 48 kHz mix with 2 ms ramps, and movie filtering at 1080 lines. If performance drops, turn off movie filtering, final-picture smoothing and double resolution, then try them separately. Desktop texture packs, network sessions and the recompiled comparison build stay on desktop.

## Build a local APK

Use a Linux x86-64 host with Python 3.10 or newer, JDK 17, Android SDK Platform 36, Build Tools 34.0.0 and NDK r27d (27.3.13750724). Start with this branch and its matching Katana submodule. Download [SDL3-devel-3.4.22-android.zip](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22) from SDL’s release assets. The [build script](../tools/swd_android.py) checks its size and SHA-256 before reading the official AAR. Keep the ZIP, build output, temporary files and signing key outside Git.

```sh
export ANDROID_HOME=/path/to/android-sdk
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/27.3.13750724"
export OUT=/path/outside/git
mkdir -p "$OUT/tmp"
export TMPDIR="$OUT/tmp"
python3 -B tools/swd_android.py --scratch "$OUT/builds" \
  --sdl "$OUT/SDL3-devel-3.4.22-android.zip"
```

If the installed platform is in another SDK, pass `--platform-jar /path/to/android-36/android.jar`. The tool runs the [JDK checks](../android/tests/PadTest.java), builds one C unit at a time, links the SDL entry point, checks [16 KiB ELF alignment](https://developer.android.com/guide/practices/page-sizes), compiles the Java front end and signs a local debug APK. It verifies the signature, ZIP alignment, manifest and file list before printing the APK path and SHA-256. It uses the same debug keystore in the scratch root for subsequent builds. Keep it private and use it only for local testing.

For packaging tests that need neither a disc nor the SDK, run

```sh
python3 -B -m unittest discover -s tests -p test_swd_android.py
```

## Implementation and verification

The [launcher](../android/src/io/github/codalilitari/opendemolition/Launcher.java) passes the chosen URI to an unexported [SDL activity](../android/src/io/github/codalilitari/opendemolition/Player.java) in its own process. The SDL thread opens the file read-only and passes a descriptor to the native player. The [disc reader](../katana-recomp/docs/disc-images.md) owns the duplicated stream. The [touch layer](../android/src/io/github/codalilitari/opendemolition/TouchPad.java) sends key transitions to SDL and releases held buttons on cancellation, focus loss and pause. This preview uses `--classic` for offline play, including the [original controller timing](controls.md). It still runs [native C](native.md#what-runs).

The [ES renderer](../katana-recomp/docs/play.md) shares the desktop drawing path. Linux software rendering under Mesa matched desktop OpenGL at seven sampled frames covering the opening, menus and gameplay. A 5,530-frame ES 3.0 run drew all 4,704 render requests and the game read two frames back. The test used the same disc through a previously positioned descriptor for ES and a path for desktop.

The launcher’s [argument builder](../android/src/io/github/codalilitari/opendemolition/PlayerOptions.java) and [startup report](../android/src/io/github/codalilitari/opendemolition/StartupReport.java) were exercised with that ES player on Linux. Each of six settings combinations drew 413 of 413 scenes with no dropped or unsupported draws. The one-thread software renderer could not sustain real time. With SDL’s dummy audio device, the queue started four times at defaults, three times with only enhanced audio and 203 times with all options on. This test checks argument handling and reporting. It does not measure phone performance or audible quality.

A separate Linux AArch64 headless build used NDK Clang, glibc and [QEMU user mode](https://www.qemu.org/docs/master/user/main.html) with a Cortex-A76 CPU model. All 21 [native scripts](../tools/check_native.py) matched the [reference hashes](../data/native-us-v1.001.json) for both the picture records and the standard WAV. All 21 also matched with HD sound. This exercises Arm code generation and the mixer. Android’s system libraries, audio routing, UI and GPU drivers still require hardware checks.

The Arm runner also completed an 18,600-frame [Droid Hunt](saves.md#saving-after-a-match) using the analog reference input. A fresh process loaded the saved pilot over 720 frames and retained the complete Windows headless card byte for byte (`e1fecf5b228d0030f980882fb898ebb81f7a7462eaea294e461a04b24075e0fc`).

A second run used the digital buttons in [TouchPad.java](../android/src/io/github/codalilitari/opendemolition/TouchPad.java). The host test sent their key transitions to SDL with `KR_PLAY_INPUT`. Desktop GL and ES each drew 16,940 of 16,940 scenes and saved three droids and one hunt. Replaying the 256 controller changes from the desktop player’s `KR_LOG_INPUT` output on the Arm runner produced the same card. All three cold loads read the saved result and left the 131,072 bytes unchanged (`868acfb2e2940d5cd33e7412f27ba15adc03b767d3a2a601e69eaf431d103f44`).

The digital route replaces the analog steering values with full left, neutral or full right. Compare scores only for matching inputs. Android touch delivery still needs a physical test.

### Device checklist

- [ ] Check the first launch, a bad selection, reselection and a second launch after Android has reclaimed the process.
- [ ] Run the startup check with the default settings, then each enhancement. Watch for missing colors, cut-off controls, clicks, drifting sound and queue restarts.
- [ ] Try a physical gamepad and simultaneous touch steering, firing and acceleration. Rotate the device and suspend and resume mid-match. Check for a blank frame or held controls.
- [ ] Finish a Droid Hunt, [save the result](saves.md#saving-after-a-match), close the player, and load the same pilot after a cold start.
- [ ] Record the device, Android version, GPU, screen size and settings before recommending defaults. Verify on a 16 KiB page-size device as well as a 4 KiB device.
