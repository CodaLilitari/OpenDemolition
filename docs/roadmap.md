# Roadmap

Andrei's goals for the project: the Dreamcast release as the base, online PC multiplayer with modern netcode, HD texture packs, and quality-of-life work including mouse and keyboard play. Phases run roughly in order, but the runtime modules in phase 3 can be built side by side once the interfaces from phase 2 exist.

## Phase 0: disc and survey (in progress)

- [x] Read the CHD and GDI images, verify decoded hunks, map LBAs, read IP.BIN and ISO 9660 (`tools/`)
- [x] Fingerprint the build and every file (`data/`)
- [x] Identify the SDK and middleware in `1ST_READ.BIN` ([disc-notes.md](disc-notes.md))
- [ ] Find out whether the `.EXP` containers hold code (their loader in `1ST_READ.BIN`)
- [ ] A symbol map: library functions named from their error strings and from known Katana and CRI entry points

## Phase 1: the recompiler

- [ ] SH-4 decoder and disassembler for the whole instruction set, FPU included (`FPSCR.PR`, `SZ` and `FR` modes, which change what the same opcode means)
- [ ] Code and data separation and function discovery from the entry point `0x8C010000`, with literal pools, jump tables and the call graph
- [ ] C emitter: one C function per game function, delay slots, `T`/`S`/`M`/`Q` flags, `MAC`, the FPU in single and double mode, store queues
- [ ] Indirect branches (`jsr @Rn`, `jmp @Rn`, `braf`, `bsrf`) through a dispatch table, falling back loudly when an address is unknown
- [ ] Tests: per-instruction unit tests, and differential runs of short sequences against a reference model written from the SH-4 manual

## Phase 2: runtime skeleton

- [ ] Memory map: 16 MB main RAM and its mirrors, 8 MB video RAM (64-bit and 32-bit views), 2 MB sound RAM, the P0 to P4 areas, on-chip registers
- [ ] BIOS calls done in C (system info, GD-ROM commands, flash), so no Dreamcast BIOS is needed
- [ ] GD-ROM reads straight from the user's CHD or GDI, CD audio included
- [ ] Holly interrupts, the SH-4 timer unit, DMA (channel 2 to the tile accelerator), vertical blank
- [ ] Headless mode with tracing, for tests and agents
- [ ] Stable C interfaces for the modules below, each documented in `docs/workpackages/`

## Phase 3: hardware modules (parallel)

- **Graphics.** PowerVR2 tile accelerator display lists to a modern GPU (OpenGL 3.3 first, through SDL3), render-to-texture, internal resolution scaling, widescreen.
- **Audio.** AICA: the game ships its own ARM7 driver (`AUDIO64.DRV`), so either run the ARM7 code or replace the driver's command interface in C. CD audio music from the disc. ADX streams play through the game's own recompiled CRI code once AICA works.
- **Input.** Maple bus controllers and VMUs; a mapping layer for keyboard and mouse, with rebinding.
- **Movies.** Sofdec decodes on the SH-4, so movies should work through the recompiled CRI code once CPU, PVR and AICA do.
- **Saves.** VMU images stored as files.

## Phase 4: quality of life

- Mouse and keyboard as first-class controls: mouse aim and turret control where the game allows, rebindable keys, on-screen prompts to match.
- High resolution, widescreen with correct HUD placement, uncapped or interpolated frame rate if the game logic allows it.
- Shorter loading: the game streams from a GD-ROM at disc speed; reading from a fast drive or from memory should cut load times sharply.

## Phase 5: HD texture packs

- Hash every texture at upload time (texture data plus palette and format), dump on request, and replace from a pack folder of PNG or DDS files named by hash.
- Hook at the Kamui2 texture-load calls where possible, so packs key on whole textures rather than on video RAM writes.

## Phase 6: online multiplayer

- The game already has 2 to 4 player modes on one console. Online play keeps that game logic and synchronises inputs instead of game state.
- First deterministic lockstep with input delay (peer to peer over UDP, with a relay fallback), then rollback in the GGPO style, which needs fast save states taken at frame boundaries.
- Each player sees their own viewport full screen instead of a split screen.
- Determinism checks built in: per-frame hashes of game state exchanged between peers, so desyncs are caught and logged.
