# OpenDemolition roadmap

[OpenDemolition v0.8.0](https://github.com/CodaLilitari/OpenDemolition/releases/tag/v0.8.0) is the [native C source port](native.md) as a [download that is ready to play](play.md#the-downloads), for Windows, Linux and macOS. The user’s disc supplies the data. The [recompiled reference](play.md#recompiled-reference) is a separate, optional build.

**How we got here.** The first builds used [Katana](https://github.com/CodaLilitari/katana-recomp) to recompile the Dreamcast executable. Those builds gave us a way to compare each replacement as the game and its libraries moved to C. The [current build](native.md#what-runs) uses Katana’s native services. The following milestones retain the history of the earlier builds.

## Android

[Android preview 1](https://github.com/CodaLilitari/OpenDemolition/releases/tag/v0.5.0-android-preview.1) is available for offline testing on ARM64 phones and tablets with Android 9 or later and OpenGL ES 3.0. The [device checklist](https://github.com/CodaLilitari/OpenDemolition/blob/v0.5.0-android-preview.1/docs/android.md#device-checklist) is still open. Windows and Linux remain the stable platforms.

- [x] Cross-compile the C player and link it with [SDL3 for Android](https://wiki.libsdl.org/SDL3/README-android). Keep the disc and generated game files out of the app.
- [x] Exercise OpenGL ES 3.0 on the host. Compare the opening, menus and gameplay with desktop OpenGL at seven sampled frames.
- [x] Build the Android launcher, file handoff and touch controls. Check the signed APK, its libraries and the host-side input tests.
- [x] Check picture records and both audio modes on Linux AArch64. Compare a [Droid Hunt save and cold reload](https://github.com/CodaLilitari/OpenDemolition/blob/v0.5.0-android-preview.1/docs/android.md#implementation-and-verification) with the desktop and ES players using the same controls.
- [ ] On hardware, use Android’s file picker to select a US V1.001 CHD. Check the launch, rendering, audio and private save storage.
- [ ] Check gamepad input, sound and app suspension on a device. Finish a Droid Hunt and [load the result after restarting](saves.md#saving-after-a-match).
- [ ] Check touch controls and performance before recommending settings. Keep Android in preview until these on-device checks pass.

## Phase 0: disc and survey

- [x] Identify the build; hash the image, IP.BIN, the boot file and every file ([disc-notes.md](disc-notes.md))
- [x] Identify the linked libraries and their versions
- [x] First pass at direct hardware access by game code ([code-layout.md](code-layout.md)). Timing, interrupts, the disc, input, saves and sound stay behind the libraries; graphics does not: the game pushes tile-accelerator data through the store queues itself, much as Luxoflux bypassed Sony's libraries on the PlayStation ([Vigilante 8, Development](https://en.wikipedia.org/wiki/Vigilante_8)). So katana-recomp needs a tile-accelerator command translator for this game
- [x] Locate the [EXP loaders](containers.md) and check the structure of all ten files against their manifest hashes
- [ ] Check for any execution from loaded resources outside the observed BIN fixup path
- [x] Compilers: GCC for the game code (libgcc helpers and GCC's register-save order), a different one for the libraries, probably Hitachi's SHC ([code-layout.md](code-layout.md)). The GCC version is still open; it matters for the decompilation track
- [x] Symbol map started ([symbols/swd_us_v1.001.csv](../symbols/swd_us_v1.001.csv)), seeded from CRI's error strings
- [x] Identify `0x8C0C6604` (`build_polygon_header`) and `0x8C039FCA` (`copy_aligned_8`), which the game calls around its store-queue transfers ([symbol map](../symbols/swd_us_v1.001.csv), [queue survey](graphics.md))

## Phase 1: bring-up on katana-recomp

- [x] Recompile, compile and link the whole boot executable; run headless into Kamui2's initialisation
- [ ] The game's config: entry point, library versions, any code loaded at run time
- [x] Interrupts and virtual time carry startup through its vertical-blank waits. See [the headless cases](startup.md).
- [x] Reach front-end logic with scripted input, including a prompt retry and three screen handlers
- [x] Observe 15 selection-stream callbacks, all Desert sectors and repeated frame and object-pair work in [matched headless runs](startup.md)
- [x] Pause and resume object-pair processing with two Start presses in the level loop
- [x] [Survey store-queue destinations and check polygon positions](graphics.md) in the headless cases
- [x] Confirm two different selection streams and the track 5 pause and resume sequence with [CD audio timing](startup.md#cd-audio-and-selection)
- [x] Reach [all eight level loops](arenas.md) using timed direction changes and verify selected resources
- [x] Compare [vehicle and camera positions](motion.md) under neutral, Up and Up + Right input
- [x] Align [48 offline previews with position visits](motion.md#when-the-images-change) and identify the first changed pixels around the Desert input
- [x] Resolve the observed differences in Hoth, Mos Eisley and the steering case on the two tested builds ([FSCA retest](arenas.md#cross-platform-retest))
- [x] [Inspect offline render requests](preview.md) in all eight arenas and compare 21 RGB hashes across three compiler builds
- [x] [Run live in a window](play.md): GPU frames for 16 cases within tolerance of the CPU preview, paced at 60 frames per second
- [x] See the startup movies, the title, the memory-unit question and the main menu on screen (the movies were wrong until [14 December](preview.md#the-logos-reference-changed-on-14-december))
- [x] Run the play build on Windows and on a hardware GPU driver (NVIDIA, 14 and 15 December; all eight arenas on [19 December](agent.md#verified-behavior))
- [ ] Compare against independent hardware captures and test framebuffer writes and scanout

## Phase 2: playable

- [x] Finish a [scripted Droid Hunt, save it to a VMU and reload the changed counter](saves.md#saving-after-a-match)
- [ ] Play through full matches by hand across arenas, vehicles, weapons and split screen
- [x] List the [library boundary](library-boundary.md): 186 functions, 73 with hardware behind them
- [x] Profile the boundary at run time: [185 functions called, 57 reaching a device](library-boundary.md#what-the-runs-show); the game's own code touches only the tile accelerator, the store-queue registers and the frame buffer
- [x] Sound on the baseline, part one: [effects, movie soundtracks and streams mixed](sound.md) from the sound driver's requests; the `logos` render agrees with the disc's own soundtracks
- [x] Sound on the baseline, part two: [the disc's music](sound.md#the-music), mixed from exported track files at the level the game sets; a play-build sound queue that follows the device's clock
- [x] Sound on the baseline, part three: the game [sees its effects play and end](sound.md#what-the-driver-reading-settled) (request `0xAD` in Katana's cursor model), with [new references](startup.md#the-references-changed-on-14-december-2026) for 20 of the 21 cases
- [x] An optional [gain and pan ramp](sound.md#the-ramp-experiment), off by default, for Coda to A/B
- [ ] Listen on speakers and compare the [optional ramp](sound.md#the-ramp-experiment) with the original transitions. The [Windows device checks](native.md#verification) measured the output path.
- [x] Replace all [179 game-facing library entries](libraries.md) and build them into the default player.
- [x] Files: [the interface is mapped](files.md), Katana has the native library, and [`native/`](../native) puts it at this game's addresses
- [x] Files: the native library [checked call by call](files.md#checked-call-by-call) against the game's own over all 21 cases (436,461,846 calls, no difference; Linux and GCC only)
- [x] Scripted cases that [follow the game](startup.md#scripts-that-follow-the-game) (`--follow`), and a [random seed that can be set](../native/swd_seed.c): with both, all 21 cases pass on the native file library
- [x] Files: [instant reads](files.md#instant-reads) as an experiment (`SWD_INSTANT_FILES`): all 21 cases pass, and a level is reached about 190 frames sooner
- [x] Verify [native picture and audio references](native.md#check-the-native-game-with-your-own-disc) for all 21 cases on Windows and Linux, with both audio modes.
- [ ] Decide whether to enable [instant reads](files.md#instant-reads) by default. This remains an experiment.
- [x] Use the [native frame clock](../katana-recomp/runtime/standalone/kr_frame.c) in the default player. The [network handshake](native.md#saves-and-online-play) checks build identity before a match.
- [x] Give the game its last frame back: `0x8C057EC0` reads the frame buffer for its transitions, and the play build writes the GPU's frame there when it does (Katana bbdd584)
- [x] Connect the [native sound library](../port/console_sound.c) and [movies](../port/console_films.c) to the [mixer](sound.md). The [HD audio option](sound.md#optional-hd-audio) covers effects, voice, movie audio and music.
- [x] VMU saves as files on the baseline: Katana's memory unit, the game's own save library; the game creates its save and loads it ([saves.md](saves.md), checked by `tools/check_saves.py`)
- [x] The save library replaced natively, making the same unit byte for byte ([saves.md](saves.md#the-native-library), `tools/check_saves.py --native`)
- [x] Play straight from the CHD or GDI image, checked against the build's boot file ([play.md](play.md#from-the-image), Katana 7dbe099)
- [x] Releases for Windows and Linux that build the player from the player's own disc ([v0.1.0 to v0.4.0](https://github.com/CodaLilitari/OpenDemolition/releases), 19 to 22 December)
- [x] A release that builds with GCC on Linux, the usual compiler there (v0.3.1)
- [x] The newest controller reading in the player that setup builds, with no press lost, and agreed between two players online (v0.4.0)
- [x] Native file and save libraries in the player built by v0.5.0 Setup.
- [x] [Downloads that are ready to play](play.md#the-downloads) for Windows, Linux and macOS, with a [start window](../launcher/start.c) in place of Python. GitHub [tests, builds and starts them](native.md#what-github-checks) with every push (v0.5.1).
- [x] [The recompiled game](play.md#the-recompiled-game) as a choice in the start window, translated from the player's own disc as it starts (v0.6.0).
- [ ] Play it on a Mac.

## Phase 3: quality of life

- [x] [Keyboard, mouse and gamepad](controls.md): a layout for this game (`play/controls.txt`), rebinding by file, every gamepad connected, the mouse steering with the game's steering curve undone; staged keys and mouse reach the game exactly as a controller script does. Nobody has played with it yet
- [x] Measure what each control does, how the game steers, and how old the controller readings are that it acts on ([controls.md](controls.md#steering))
- [x] [A page to change them](controls.md#changing-them) in the start window: keys, mouse buttons, wheel and gamepad, mouse steering, vibration, who plays on this computer. It works while the game runs, too (v0.7.0)
- [x] [The menus with a mouse](controls.md#the-menus): point, click, wheel, right button to go back; Esc pauses and goes back instead of quitting; names are written with the keyboard (v0.7.0)
- [ ] The same page for a player that was built with Setup.pyw
- [ ] Hands on it: whether the layout and the mouse's settings feel right, on Windows, with a real gamepad
- [x] [Two players](controls.md#two-players), split screen: a second controller in port B (Katana 2af2a47), the keyboard and a gamepad, checked end to end on Tatooine
- [x] [Three and four players](controls.md#three-and-four-players) (MULTI PLAYER GAMES), on one screen and [online](online.md#in-game-online-menu): the fourth controller answers, all views are drawn, and the Online menu asks for how many (23 December)
- [x] [Vibration](controls.md#vibration): the gamepad in a player's hands shakes when the game runs the motor in their controller, and every player can turn that off in the game (v0.6.0)
- [ ] Whether the vibration feels right on a real gamepad
- [x] Offer 1× to 8× rendering, [antialiasing, final picture filtering and HD cinematics](play.md#optional-enhancements). The native player adds surface filtering, linear-light downsampling, sharpening and a one-launch 4K preset (v0.8.0).
- [x] [Widescreen](play.md#widescreen): more of an arena at both sides, the display at the edges, for windows of any shape, online each player their own (v0.6.0)
- [x] [60 pictures a second in every match](play.md#faster-than-the-console). The console had 30 with three or four players, and with two views one above the other (v0.7.0)
- [ ] More than 60 pictures a second, for displays that show more
- [ ] Improve frame pacing on slower devices.
- [x] [Shorter loading](play.md#faster-than-the-console): from the menus to an arena in 3 seconds instead of 8.5 to 11 (v0.7.0). The game is notorious for long loads on the console

## Phase 4: HD texture packs

- [x] Dump and replace textures through katana-recomp's [texture packs](play.md#texture-packs): `--dump-textures`, `--textures`, a digest of each decoded texture (15 December)
- [x] Every texture the arenas show from scripts, with a list of how each is drawn: [`tools/dump_textures.py`](../tools/dump_textures.py), 1,551 textures (15 December)
- [x] A first pack: all of them four times the size by an image model ([PBRify V4](play.md#texture-packs)), 1,532 images, on Andrei's PC, outside this repository (15 December)
- [x] [Preload 1,520 replacement textures](native.md#full-matches-and-platform-checks) on a Windows GPU. The full Droid Hunt used 590 of them.
- [ ] Review the pack by eye during play and find textures the scripts miss.
- [x] Provide [local texture pack tools](play.md#texture-packs). Keep original and enhanced game assets out of the source release.

## Phase 5: online multiplayer

- [x] [Save states](state.md) and a fingerprint of the machine every frame (Katana 322468c, headless): rewinds and a load in a new process go on the same, frame for frame, and taking them changes nothing
- [x] Quick save and load in the play build (F5, F9), with the renderer's own state (Katana 1a4166a)
- [x] Windows and Linux compared frame for frame: the same at every frame but for the frames the game reads back from the GPU ([state.md](state.md#linux-and-windows))
- [x] The frames the game reads back made the same on every host, drawn again on the CPU (Katana 034502a): Linux and Windows the same at every frame, and the same state file byte for byte
- [x] Lockstep over UDP with input delay, two processes on one machine first, a desync caught by the fingerprints (Katana 10cc555): the two-player route played between two play builds, the same at every frame on Linux and on Windows, and Linux and Windows the same ([online.md](online.md))
- [x] Rewind checkpoints that copy only the pages written (Katana b092b7e): all 21 cases rewound every 10 frames, every page checked, nothing different ([state.md](state.md#rewinding))
- [x] Rollback (Katana 6d02665): the two-player route over 60 to 130 ms of line each way, up to 12 rollbacks, the same game as lockstep at every frame ([online.md](online.md#rollback))
- [x] Keeping time with the other PC (Katana 25e6ae2): the longest rollback 3 frames instead of 7 on a 60 to 70 ms line
- [x] Hosting and joining from the game's own [Online menu](online.md#in-game-online-menu) (v0.3.0), in lockstep
- [x] Rollback from that menu, on for both players to begin with, over lines that also lose packets, and against v0.3.x (v0.4.0)
- [x] The same at full speed on a Windows PC, in a player that setup built there, frame for frame as on Linux; and [steadier pictures](online.md#what-has-been-tested) when both players steer (22 December)
- [ ] A match between two PCs over the internet, with Andrei
- [x] Online, each player sees only [their own view](online.md#your-own-view), on the whole screen, and hears what is around them. Players who share a computer [keep the split screen](#phase-3-quality-of-life), as Andrei wishes (v0.7.0)
- [x] [A page until everybody is there](online.md#until-everybody-is-there), with the address for the others and an optional request to open a port on the router, and a way back into the game (for v0.8.0). [x] A real router opens the port, renews it and closes it again (31 December)
- [ ] A lobby and relay, for those whose router cannot do that: OpenMKGold has the server and Katana the player's side of the relay; this game's menu has neither yet

## End state: a true port

Andrei set this goal on 18 December 2026. [v0.5.0](native.md#what-runs) runs the reachable game code and library replacements in C. The default player has no generated game functions or fallback to translated instructions. The disc still supplies constants, tables and initialized data at their original addresses.

[Verification](native.md#verification) records what was compared, the controls used and what still needs testing.

- [x] **Begin.** The tools, the way a routine in C takes a recompiled one's place, and the first 17 routines: the ground of an arena (22 December 2026, [port.md](port.md)).
- [x] **Drawing.** Everything the game draws during a match: ground, water, roads, sky, fog, models, what can be seen through, pictures and text, with the maths under it. 147 routines, 10.4% of the code (22 December 2026).
- [x] **Things.** What the things in an arena are made of, the lists and the tree they are in, how they move by themselves, what they bump into, how they find a way. 331 routines, 17.1% of the code (22 December 2026).
- [x] **A match.** Vehicles, what each has of its own, how the computer drives them, weapons, helpers, damage, effects, the display, voices, droids, and everything in the eight arenas. 850 routines, 74.3% of the code (22 December 2026). A match that has been loaded runs in C, but for the loop that calls it and the libraries.
- [x] **A stack of the game's own.** Online play goes back in time, and it can now go back into the middle of a C function that waits for a frame ([port.md](port.md#what-goes-on-for-many-frames), 22 December 2026).
- [x] **All of the game's own code.** Loading an arena, films and music, the menus with all their pages, and the loop around everything. 1,114 routines, everything that anything in the program leads to (23 December 2026).
- [x] **Name and map the game code.** Every routine is on [a list](../symbols/swd_us_v1.001-routines.csv) with its size. What each one does, and what the data it works on is, stands in [`port/`](../port), a file for each part of the game ([port.md](port.md)).
- [x] **Replace game functions natively, family by family.** Each one stands where the recompiled code stood and was checked against it: same inputs, same observable behaviour, frame fingerprints agreeing.
- [x] **The libraries.** All [179 game-facing entries](libraries.md) have C replacements, including the system services, disc, video, sound, input and save functions. In all 94 runs that need no memory unit every frame and picture is the same as with the original's ([how that was compared](libraries.md#how-it-is-compared), 29 December 2026).
- [x] **Track coverage honestly.** A running count of game functions (and, where it can be measured, executed instructions) that are native versus still recompiled, published in the docs the way the library boundary is. "True port" is a claim this number has to earn. `python3 -B tools/swd_port.py coverage` counts, and [port.md](port.md) has the number.
- [ ] **Matching decompilation where it helps.** Readable C that compiles back to the original bytes is the strongest evidence a replacement means what the original meant. It needs the exact original compiler (the GCC version question in phase 0 matters here), and decompiled code is derived from the game, so that track lives in a separate repository; public or private is Andrei's call. Where matching is impractical, behaviour-verified native reimplementation against the baseline is the standard — the goal is a maintainable port, not byte identity for its own sake.
- [x] **Separate the players.** The [default build](native.md) excludes the recompiler, generated game code and the old device, sound-register and BIOS translation units. A separate [reference build](play.md#recompiled-reference) remains available for comparison.
- [x] **Keep the recompiled game as a choice** in the start window, as Andrei wishes (29 December 2026, on main). The download has [Katana's recompiler](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/translate.md) in it, which translates the program on the player's disc [as it starts](play.md#the-recompiled-game), so nothing of the game has to be handed out and nobody needs a compiler.

Further work can improve readability and document the data that the port reads from the disc. Keep the reference available for [comparisons](native.md#verification).
