# OpenDemolition roadmap

[OpenDemolition](../README.md) targets a native PC build of the Dreamcast release. The current [headless tests](startup.md) reach all eight level loops, and the game [runs in a window](play.md) with live input and [sound](sound.md). **On 14 December Andrei decided that the approach below stands**: what boots today, with the libraries recompiled over device models, is the baseline, and the work now is [replacing the libraries natively](library-boundary.md). **On 18 December he set the end state explicitly**: this becomes a true port, not merely a recompilation — the recompiled game code is itself replaced, function by function, with readable native source (see [End state](#end-state-a-true-port)). The [v0.2.0 launcher](play.md#one-time-setup) builds a player from a disc image. The [Windows GPU checks](agent.md#verified-behavior) reached all eight arenas. [Mouse and keyboard controls](controls.md), [texture packs](play.md#texture-packs) and [online play](online.md) are available for testing. Complete matches and two-PC sessions still need verification.

**The approach** (agreed 9 December 2026) is [katana-recomp](https://github.com/CodaLilitari/katana-recomp)'s design ([architecture](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/architecture.md)): recompile Luxoflux's game code ahead of time, replace the SDK libraries the game calls (Shinobi 1.68, Kamui2, CRI ADX/ADXF and Sofdec) with native code, and handle hardware at register level only where the game's own code touches it directly. Recompilation is how the game is brought up and how every replacement is checked; it is not where the project stops. The generic work happens in katana-recomp, which this repository uses as a submodule; this repository holds what is specific to Demolition.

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

- [ ] Play whole matches: arenas, vehicles, weapons and split screen
- [x] List the [library boundary](library-boundary.md): 186 functions, 73 with hardware behind them
- [x] Profile the boundary at run time: [185 functions called, 57 reaching a device](library-boundary.md#what-the-runs-show); the game's own code touches only the tile accelerator, the store-queue registers and the frame buffer
- [x] Sound on the baseline, part one: [effects, movie soundtracks and streams mixed](sound.md) from the sound driver's requests; the `logos` render agrees with the disc's own soundtracks
- [x] Sound on the baseline, part two: [the disc's music](sound.md#the-music), mixed from exported track files at the level the game sets; a play-build sound queue that follows the device's clock
- [x] Sound on the baseline, part three: the game [sees its effects play and end](sound.md#what-the-driver-reading-settled) (request `0xAD` in Katana's cursor model), with [new references](startup.md#the-references-changed-on-14-december-2026) for 20 of the 21 cases
- [x] An optional [gain and pan ramp](sound.md#the-ramp-experiment), off by default, for Coda to A/B
- [ ] Sound on the baseline, what is left: the new references confirmed on Windows, a digest per case, a verdict on the ramp, the play build heard on a real device
- [ ] (under way on the branch [`native`](https://github.com/CodaLilitari/OpenDemolition/tree/native)) Replace the libraries family by family, in [this order](library-boundary.md#order): sound, files, controller, movies, graphics, system and timing, saves
- [x] Files: [the interface is mapped](files.md), Katana has the native library, and [`native/`](../native) puts it at this game's addresses
- [x] Files: the native library [checked call by call](files.md#checked-call-by-call) against the game's own over all 21 cases (436,461,846 calls, no difference; Linux and GCC only)
- [x] Scripted cases that [follow the game](startup.md#scripts-that-follow-the-game) (`--follow`), and a [random seed that can be set](../native/swd_seed.c): with both, all 21 cases pass on the native file library
- [x] Files: [instant reads](files.md#instant-reads) as an experiment (`SWD_INSTANT_FILES`): all 21 cases pass, and a level is reached about 190 frames sooner
- [ ] References of its own for the native-library build; whether instant reads become the default
- [ ] Frames whose length the runtime decides: the game measures each frame with the timer, so play is not the same to the last digit when a library's timing changes (and online play needs it)
- [x] Give the game its last frame back: `0x8C057EC0` reads the frame buffer for its transitions, and the play build writes the GPU's frame there when it does (Katana bbdd584)
- [ ] The mixer moves under the sound library and ADX replacements, unchanged: effects, voice clips, movie audio, and music from the CD audio tracks
- [x] VMU saves as files on the baseline: Katana's memory unit, the game's own save library; the game creates its save and loads it ([saves.md](saves.md), checked by `tools/check_saves.py`)
- [x] The save library replaced natively, making the same unit byte for byte ([saves.md](saves.md#the-native-library), `tools/check_saves.py --native`)
- [x] Play straight from the CHD or GDI image, checked against the build's boot file ([play.md](play.md#from-the-image), Katana 7dbe099)
- [x] Releases for Windows and Linux that build the player from the player's own disc ([v0.1.0 to v0.4.0](https://github.com/CodaLilitari/OpenDemolition/releases), 19 to 22 December)
- [x] A release that builds with GCC on Linux, the usual compiler there (v0.3.1)
- [x] The newest controller reading in the player that setup builds, with no press lost, and agreed between two players online (v0.4.0)
- [ ] The native file and save libraries in the player that setup builds

## Phase 3: quality of life

- [x] [Keyboard, mouse and gamepad](controls.md): a layout for this game (`play/controls.txt`), rebinding by file, every gamepad connected, the mouse steering with the game's steering curve undone; staged keys and mouse reach the game exactly as a controller script does. Nobody has played with it yet
- [x] Measure what each control does, how the game steers, and how old the controller readings are that it acts on ([controls.md](controls.md#steering))
- [ ] Hands on it: whether the layout and the mouse's settings feel right, on Windows, with a real gamepad
- [x] [Two players](controls.md#two-players), split screen: a second controller in port B (Katana 2af2a47), the keyboard and a gamepad, checked end to end on Tatooine
- [x] [Three and four players](controls.md#three-and-four-players) (MULTI PLAYER GAMES), on one screen and [online](online.md#in-game-online-menu): the fourth controller answers, all views are drawn, and the Online menu asks for how many (23 December)
- [ ] Vibration
- [ ] Widescreen with the HUD placed correctly, high resolution, frame pacing
- [ ] Shorter loading (the game is notorious for long loads on the console)

## Phase 4: HD texture packs

- [x] Dump and replace textures through katana-recomp's [texture packs](play.md#texture-packs): `--dump-textures`, `--textures`, a digest of each decoded texture (15 December)
- [x] Every texture the arenas show from scripts, with a list of how each is drawn: [`tools/dump_textures.py`](../tools/dump_textures.py), 1,551 textures (15 December)
- [x] A first pack: all of them four times the size by an image model ([PBRify V4](play.md#texture-packs)), 1,532 images, on Andrei's PC, outside this repository (15 December)
- [ ] A person looking at it on a real GPU, and the textures the scripts never reach
- [ ] Packs are made from the game's art, so they are distributed separately and never live in this repository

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
- [ ] Each player sees their own viewport full screen instead of a split screen
- [ ] A lobby and relay: OpenMKGold has the server and Katana the player's side of the relay; this game's menu has neither yet

## End state: a true port

Set by Andrei on 18 December 2026. A recompilation with native libraries is the road, not the destination. The destination is a true port: Luxoflux's game logic as readable native source that a person can maintain, extend and fix — with no generated recompiled code and no Dreamcast device models in the shipping build. The disc still supplies the game's data; the code that runs is ours.

How it gets there, in order:

- [x] **Begin.** The tools, the way a routine in C takes a recompiled one's place, and the first 17 routines: the ground of an arena (22 December 2026, [port.md](port.md)).
- [x] **Drawing.** Everything the game draws during a match: ground, water, roads, sky, fog, models, what can be seen through, pictures and text, with the maths under it. 147 routines, 10.4% of the code (22 December 2026).
- [x] **Things.** What the things in an arena are made of, the lists and the tree they are in, how they move by themselves, what they bump into, how they find a way. 331 routines, 17.1% of the code (22 December 2026).
- [x] **A match.** Vehicles, what each has of its own, how the computer drives them, weapons, helpers, damage, effects, the display, voices, droids, and everything in the eight arenas. 850 routines, 74.3% of the code (22 December 2026). A match that has been loaded runs in C, but for the loop that calls it and the libraries.
- [x] **A stack of the game's own.** Online play goes back in time, and it can now go back into the middle of a C function that waits for a frame ([port.md](port.md#what-goes-on-for-many-frames), 22 December 2026).
- [x] **All of the game's own code.** Loading an arena, films and music, the menus with all their pages, and the loop around everything. 1,114 routines, everything that anything in the program leads to (23 December 2026).
- [x] **Name and map the game code.** Every routine is on [a list](../symbols/swd_us_v1.001-routines.csv) with its size. What each one does, and what the data it works on is, stands in [`port/`](../port), a file for each part of the game ([port.md](port.md)).
- [x] **Replace game functions natively, family by family.** Each one stands where the recompiled code stood and was checked against it: same inputs, same observable behaviour, frame fingerprints agreeing.
- [ ] **The libraries under it.** What the C still calls in recompiled code is Sega's and CRI's: 73 functions with hardware behind them, and the plain ones around those ([library-boundary.md](library-boundary.md)).
- [x] **Track coverage honestly.** A running count of game functions (and, where it can be measured, executed instructions) that are native versus still recompiled, published in the docs the way the library boundary is. "True port" is a claim this number has to earn. `python3 -B tools/swd_port.py coverage` counts, and [port.md](port.md) has the number.
- [ ] **Matching decompilation where it helps.** Readable C that compiles back to the original bytes is the strongest evidence a replacement means what the original meant. It needs the exact original compiler (the GCC version question in phase 0 matters here), and decompiled code is derived from the game, so that track lives in a separate repository; public or private is Andrei's call. Where matching is impractical, behaviour-verified native reimplementation against the baseline is the standard — the goal is a maintainable port, not byte identity for its own sake.
- [ ] **Retire the scaffolding.** When coverage is complete, the recompiler and the device models leave the shipping build. They remain in the toolkit as the reference and the regression oracle, the way the baseline does today — checked against, no longer shipped.

The libraries need none of this: they are replaced, not decompiled. This phase is about the game's own code, and it is deliberately last — every earlier phase makes it safer, because each one shrinks what the native game code has to talk to and sharpens the reference it is checked against.
