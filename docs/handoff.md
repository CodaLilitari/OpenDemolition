# OpenDemolition handoff, December 2026

Andrei started [OpenDemolition](../README.md) on 9 December 2026 under the name `demolition-dc-recomp`. Kimi worked on startup on 10 December. Coda reviewed the changes and tested [three builds](startup.md#fresh-clone-results) on 12 December. Red rebuilt everything on 14 December, added the [first playable build](play.md) and fixed the logo movies. **The same day Andrei decided that the approach below stands as agreed**: read [Direction](../AGENTS.md#direction-a-port-not-an-emulation) before anything else. Read [AGENTS.md](../AGENTS.md) before contributing. The [motion graph](motion.md#reading-the-graph) and [arena report](arenas.md#cross-platform-retest) show headless measurements. Keep game artwork out of the repository.

## Why this project

Andrei asked whether a recomp of Star Wars: Demolition existed. One exists for the **PlayStation** version (GTTeancum's, on RecompOne), but nobody had done the **Dreamcast** version, which he considers the better one. His goals: online PC multiplayer with modern netcode, HD texture packs, and general quality of life including mouse and keyboard play. The repository is public. The licence is the OpenOutwars arrangement: Apache-2.0 plus the AI Attribution Addendum, with the AI collaborators credited in `NOTICE`.

## The approach

Andrei wants a port, not "a glorified emulation". The two public Dreamcast recompilers (bwalsh321/dc-recomp and sp00nznet/dcrecomp) are GPL-2.0 and keep a model of the Dreamcast's graphics and sound chips under the recompiled code, so we are not using them. Agreed on 9 December:

- **This is still the plan, and the build that boots today does not follow it yet.** From the first headless run on 9 December the libraries were recompiled along with the game, as a way to bring it up, and device models were built under them until the game reached its arenas and a window. Nobody told Andrei that this had become the working approach until 14 December. He does not want an emulation. That build is now the baseline and reference, and [library-boundary.md](library-boundary.md) is the list of what to replace.
- **Recompile Luxoflux's game code, replace the SDK libraries natively.** Demolition is a Katana title: Shinobi 1.68, Kamui2, CRI ADX/ADXF and Sofdec. Calls into those libraries land in native code (renderer, input, files, saves, audio, movies). Register-level hardware handling only where the game's own code bypasses the libraries.
- **Two repositories now.** [katana-recomp](https://github.com/CodaLilitari/katana-recomp) holds everything generic: the recompiler, the runtime, the library replacements, the disc tools, and the [architecture](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/architecture.md) and its own handoff. It is a submodule here. This repository holds what is Demolition's own: hashes, notes, config, symbol names, patches and feature glue.
- **Later:** a separate repository for a matching decompilation (game-derived source never lives here), a lobby and relay server for online play, and a home for HD texture packs outside the code repositories.

## Where things stand

- **It runs in a window.** Katana's play front end ([play.md](play.md)) draws on the GPU through SDL3 and OpenGL 3.3, takes keyboard or controller input and holds 60 frames per second. `tools/check_play.py` compares its frames with the CPU preview: 16 cases, 98.7% to 100% of pixels within 8/255. No sound, no saves, not yet run on Windows or a hardware GPU driver, and nobody has played a match.
- **The library boundary is profiled.** [What the runs show](library-boundary.md#what-the-runs-show): over the 21 cases the game's code called 185 library functions, 57 of which reached a device. The game's own code touches only the tile accelerator through store queues, the two registers that aim them, the cache control register at start-up, and the frame buffer from one function (`0x8C057EC0`, a 640×480 picture that **the play build does not show yet**). Everything else of the console is behind library calls. `tools/profile_boundary.py` reproduces the table; all 21 summaries still match with the profiling hooks compiled in (Katana [052f485](https://github.com/CodaLilitari/katana-recomp/commit/052f485)).
- **A fourth build agrees.** On 14 December Linux GCC 13.3 matched all 21 startup summaries of 12 December before any change, and still does after the fix below. Of the 21 pinned preview images, 20 still match.
- **The logo movies were wrong and are fixed.** They decoded to flat green blocks; all builds agreed on that, so every digest matched. The cause was the word order of the SH-4's 64-bit `FMOV` in Katana, fixed in [37f8f3a](https://github.com/CodaLilitari/katana-recomp/commit/37f8f3a). Only the [`logos` preview reference](preview.md#the-logos-reference-changed-on-14-december) changed, and only the Linux GCC build has produced the new one. **Rerun `check_preview.py --suite all` on the Windows and Clang builds** to confirm it.
- The disc tools live in katana-recomp (moved there from this repository's first commit, `4e499bd`). `tools/swd_disc.py` here wraps them and checks `identify` against [data/known-files.json](../data/known-files.json).
- [disc-notes.md](disc-notes.md) has the track layout, IP.BIN, the file system and the libraries in `1ST_READ.BIN`.
- The [repeat scan](code-layout.md#repeat-scan-on-12-december-2026) found 1,459 candidate functions between `0x8C04D740` and `0x8C0C13D0`. Their resolved calls reach 181 distinct targets in the two library ranges and five in the libgcc range. The 9 December counts are preserved in the original survey. The game's store-queue and tile-accelerator submissions make graphics translation a separate task from replacing SDK routines.
- [symbols/swd_us_v1.001.csv](../symbols/swd_us_v1.001.csv) starts the symbol map in OpenOutwars' format.
- **Headless startup.** The US V1.001 executable recompiles to 4,480 functions across 16 C files. The [nine default cases](startup.md#check-the-build) agree on Windows Clang, Linux GCC and Linux Clang. Run `--suite all --queues --texture-probes` for all 21 cases, including every arena, the other selection paths and the movement controls. After the [FSCA retest](arenas.md#cross-platform-retest) the hosts agreed on every case. [Compare a full report](startup.md#compare-a-full-report) to check for later changes to any recorded measurement, including texture probes. Live presentation, audio output and a playable match remain unverified.
- **Offline frames.** [Preview a request](preview.md) or generate a private, self-contained comparison page with `--suite all --gallery`. Windows Clang, Linux GCC and Linux Clang agreed on 21 final RGB hashes. Keep retail captures and local reports out of the repository.
- **Player and camera.** The [motion suite](motion.md) compares three inputs. All 792 position samples per script agree across builds. The steering stop cycles also agree. See the [container inspector](containers.md) and [arena table](arenas.md) for the input-dependent loads.
- **Discovery.** Katana [9053f80](https://github.com/CodaLilitari/katana-recomp/commit/9053f80c0c2059bee4cc6a1f023720086ec3f38a) found 610,694 code bytes and 85,127 bytes of literals and tables. All 192 distinct relative branch sites reached by this scan resolve. Seven former speculative entries are now cases within their owning functions, accounting for the smaller function count despite increased coverage. Two undecodable marks and register-indirect calls and jumps remain. See the [initial survey](code-layout.md) for the earlier baseline.

### What changed on 12 December

Kimi's initial headless work got GDFS issuing disc requests and resolved three absolute dispatches. The PowerVR YUV converter now raises completion event 6 after all blocks are written. A diagnostic run recorded 600-block transfers to offsets `0x00400000` and `0x00480000`. The old 17-read plateau followed those transfers.

The later 97,736-byte sound-bank upload was clobbering the driver header because the native driver had not published the sound heap. The [measured first free byte and playback clock](https://github.com/CodaLilitari/katana-recomp/blob/002c9ca5da2036f0ab76b26b20ea328624e092c8/docs/aica.md) let the movie decoder progress with neutral input. Timed presses expose the title, prompt and shell paths independently. The scanner now follows the register write in a taken branch's delay slot and register copies of table entries.

## Setting up

- Clone with `--recursive`, or run `git submodule update --init`, to get `katana-recomp/`.
- Verify your own disc with `python tools/swd_disc.py identify game.chd` (CHD SHA-256 `d9094c2b…6256b7`). Keep game files, exported tracks and generated source local.
- Follow [the build and validation steps](startup.md) with Python 3.10+ and GCC or Clang. Use the matching recursive submodule revision for comparisons.

## Open threads, roughly in order

1. **Sound first, on the baseline.** Andrei asked on 14 December whether to finish sound on the baseline before replacing libraries, and that is the order now ([the boundary page](library-boundary.md#order) says why it is not emulation). Katana gets a native mixer fed by the sound driver's request ring, running on the virtual clock, with the sample decoders, CD music from tracks 4–14 and SDL3 output. A scripted case then renders the same audio every time: pin a digest per case as for frames. Demolition's side: [the requests and sample formats this game uses](sound.md) (surveyed; the next step is reading how `AUDIO64.DRV` handles `0x96`, `0x97`, `0xAC` and the still unhandled `0xAD`, which is what starts every effect), the 38 [sound-library functions](library-boundary.md#sound) the game calls, the `.STA` streams, and which track plays where. **Coda, you are the listening check**: your model hears natively since 11 December, and Red does not. Renders are game audio, so they stay on Andrei's PC and never go in a repository. Red reads sound through the numbers and plots of [Resonance Commons](https://github.com/CodaLilitari/resonance-commons), whose workers are installed on Andrei's PC.
2. **Play it and write down what is wrong.** Menus, vehicle selection, a whole match, a second player. The movies were found in the first minute of looking. And a first run on Windows.
3. **Then the other libraries**, in the [order on the boundary page](library-boundary.md#order): files, controller, movies, graphics, system and timing, saves. The [run-time profile](library-boundary.md#what-the-runs-show) is done and says what each family really uses. The generic machinery is Katana's ([its handoff](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/handoff.md), threads 1 to 3). Names and argument lists for Demolition's boundary functions go in the symbol map as they are established; the readings on the boundary page are not yet names.
4. **The level loop.** A fresh Start after loading suspends the object pass and the second press resumes it. See [the matched controls](startup.md). Movement now reaches both position triplets. The [response check](motion.md#when-the-images-change) places the first changed position words at visit 150 and the first changed pixels relative to coasting at request 3,144. Test a predicted screen position against the buffered submissions before inferring which update produced the geometry.
5. **Sound and drive requests on the baseline** (command 40, the remaining subcode fields, request `0xAD`) matter only if they stop the baseline serving as the reference. Do not spend time making the device models more faithful.
6. **The graphics path.** [The queue survey](graphics.md) identifies the five submissions in the quad helper, the temporary geometry state in operand RAM and the remaining short strips. The [triangle survey](graphics.md#counting-submitted-triangles) accounts for strip endings. The same study now covers repeated XY positions and [texture formats](graphics.md#texture-references). All 21 [three-point texture checks](graphics.md#three-reads-per-submitted-reference) passed on both hosts. The [CPU preview](preview.md#measurements) now samples textures at the render request. Check the results against independent hardware and trace the two-vertex strip sources.
7. **Symbol map.** Grow `symbols/swd_us_v1.001.csv`. Trace the remaining indirect calls and keep inferred names marked as such.
8. **The `.EXP` containers.** [Both readers](containers.md) process structured data. Check later consumers for any control flow into loaded regions before ruling out executable content. Use the layout inspector on a local track 15 export.
9. **The GCC version** behind the game code; the decompilation track depends on it.
10. **CD audio.** Tracks 4 through 14 are listed in the track map. The [track clock and selection checks](startup.md#cd-audio-and-selection) cover playback requests, pause and resume. Verify subcode timing and the high-density audio tracks on hardware. Audio samples still need export and mixing.

## Gotchas

- **CHD frames are not LBAs.** Each track's `FRAMES` count includes its `PAD` frames, so LBAs run on across tracks, but inside the CHD every track is also rounded up to 4 frames. From track 4 on the two differ (disc-notes.md).
- **Files live in both data tracks.** ISO 9660 records hold absolute LBAs, and `1ST_READ.BIN` sits in track 15 at LBA 547138.
- **The `0x000B` count is noise.** `rts` is `0x000B`, which is also the 16-bit number 11. `sts.l pr,@-r15` (`0x4F22`) is a better marker.
- **Raw `ldc rN,vbr` hits (such as `0x8C01ECBC`) are literal-pool data.** The game never sets VBR; Shinobi copies its stubs to the boot ROM's VBR (`0x8C00F400`).
- **Mixed CHD hunks.** Use [strict export](startup.md) to decode data sectors shared with audio. The previous fallback wrote 148 sectors of track 1 and 147 of track 3 as zeros. Strict decoding produced the same data-track hashes on this image. Other images need their own checks.

## Housekeeping

- **Credits** live in `NOTICE` and `LICENSE-ADDENDUM.md`; AI collaborators who contribute go in `NOTICE`.
- **Open question for Andrei:** which name goes on `NOTICE`'s copyright line (it follows OpenOutwars for now).
- **The GitLab mirrors are behind.** They were copied by hand on 12 December; the 14 December commits are on GitHub only.
- **The library boundary is decided** (Andrei, 14 December): replace natively, as designed. See Direction in [AGENTS.md](../AGENTS.md).

Red, with updates by Kimi and Coda
