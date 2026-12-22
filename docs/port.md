# The port: the game's own code in C

Started 22 December 2026. This page is about replacing the recompiled game with code of our own, the [true port](roadmap.md#end-state-a-true-port) Andrei set as the goal. How a routine in C fits into the recompiled game, what it has to respect and how it is checked is the same for every game, and [Katana's page](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/port.md) has it. This one has what is Demolition's own.

Luxoflux's code is 1,120 routines, 439,388 bytes. Another 339 (34,868 bytes) are in the program too, but nothing leads to them. So far **17 routines, 6,816 bytes (1.6%), are C** in [`port/`](../port). `python3 -B tools/swd_port.py coverage` counts again.

| File | What it does | Routines |
| --- | --- | ---: |
| [`terrain.c`](../port/terrain.c) | The ground of an arena: loading it, how high and how steep it is, drawing it | 17 |
| [`graphics.c`](../port/graphics.c) | Describing polygons, and sending strips of them through the store queues | |
| [`library.c`](../port/library.c) | What the port calls in the libraries the game was linked with | |

It is on in every player that is built from this source, and nothing about the game changes. It is a little faster: a frame played again took 2.0 to 2.2 ms with it and 2.5 to 2.9 ms without, measured in turns on the cloud workspace during a battle on Tatooine. The two routines that draw the ground were the busiest of the game's own.

## What the game's code is like

Demolition was written in C and compiled with GCC, so its routines are ordinary functions: up to four whole numbers in `r4` to `r7`, floats from `fr4` on, a result in `r0` or `fr0`. The interesting part is what they work on. `y` points down, a cell of the ground is one unit wide, and angles are 16 bits for a full turn.

| Address | In `port/` | What |
| --- | --- | --- |
| `0x8C1F6580` | `BLOCKS` | The map: 32 by 32 pointers to blocks of 64 by 64 cells, with a border around them. `struct block`, `struct ground` and the bits of a cell's word are in [`terrain.c`](../port/terrain.c). |
| `0x8C1F2AC0` | `GROUNDS` | The kinds of ground, 52 bytes each: texture, which way round it lies, holes, and more that the driving uses |
| `0x8C1F1A70` | `LIQUID` | The height of water or lava, 64 minus the level the arena's file gives |
| `0x8C1E87A4` | `LENS` | How a point becomes a place on the screen |
| `0x8C20BF74`, `0x8C20C03C` | `CAMERA`, `VIEW_MATRIX` | From the camera to the world, and from the world to the picture |
| `0x7C001100` | | In the operand cache: a colour for each of the 32 shades of the ground |

The SH-4's second bank of floats holds the matrix that points are multiplied by, from one routine to the next. `turned` in [`swd_port.h`](../port/swd_port.h) is one of its four sums.

**What is known about the next ones.** `0x8C078800` draws a view in layers, by the bits at `0x8C0E8C60`: 8 is the sky (`0x8C05A360`), 4 the ground, 16 something in `0x8C091440`, 32 and 2 lists of objects (`0x8C077F60`), 1 `0x8C0786E0`. `0x8C055980` draws water or lava, `0x8C058A20` and `0x8C0589E0` make the fog, and `0x8C06C620` loads an arena, with a routine for each kind of piece in its file.

[`symbols/swd_us_v1.001-routines.csv`](../symbols/swd_us_v1.001-routines.csv) lists all 1,459 routines, their sizes and the names we have.

## Working on it

`BOOT` is your own `1ST_READ.BIN`, `DISC` your image, and `WORK` a folder outside the checkout.

1. **See what a stretch needs:** `python3 -B tools/swd_port.py list BOOT 8c058900 8c05a800`. Begin with routines that call nothing, or only what is C already.
2. **Read:** `python3 -B tools/swd_port.py read BOOT 8c058940`. What it prints is made from the game's code. Read it, never commit it.
3. **Write it in C** by what it does, with names of your own. `ENTER` and `SPEND` keep the time.
4. `python3 -B tools/swd_port.py table` after every change.
5. **Check:** `python3 -B tools/swd_port.py check BOOT DISC --work WORK --only 8c058940 --case desert`, then everything, then `runs`.
6. `python3 -B -m unittest tests.test_port tests.test_native_build` need no disc.

The setup window's player has the port. By hand, add it to the [build command](play.md#build-and-run):

```sh
--overrides native/port-us-v1.001.csv $(printf -- '--native %s ' port/*.c)
```

The [clean-room rules](../AGENTS.md#clean-room-no-gpl-code) hold here too. Decompiled code does not come into this repository: a routine is written anew from what it does, in our own words and order wherever the result allows it.

## What has been checked

22 December 2026, on Linux with GCC 13.3, in the [21 reference runs](startup.md):

| | Result |
| --- | --- |
| Calls compared with the original | 3,703,609 in 16 of the 17 routines, 0 differences |
| Of those, with an interrupt or a timer in between | 378,543 |
| Calls that took another time | 0 |
| Memory written without marking its page | 0 |
| All 21 runs with the C and without | Every frame the same, at the same cycle |

The 17th, `0x8C058B00`, gives the ground back when an arena is left, and no reference run leaves one. `tests/test_port_ground.c` runs it on a made-up arena, as it does the routines for loading, height, slope and light. **The original's time for it has not been compared.**

Online, in matches of 4,900 frames set up in the Online menu, with rollback, over a line that delays and loses packets:

| Host | Guest | The C ran | Result |
| --- | --- | --- | --- |
| this source | this source | on both | The two games are the same at every frame (170 ms each way, give or take 80, 5% lost). |
| this source | v0.4.0 | on neither | Both have the game that v0.4.0 has in lockstep, at every frame (80 ms, give or take 25, 2% lost). |
| v0.4.0 | this source | on neither | The same |

Two players run the C only if both have the same port ([how they agree](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/port.md#online-play)). `last-run.log` says which it was. `--no-port` in `options.txt` turns it off.

What has not been tried: Windows and macOS, and a match between two PCs.

## What is left

- **The rest of what talks to the graphics chip directly**, 27 routines. When they are C, the store queues and the tile accelerator are no longer the game's business but only that of `graphics.c`.
- **Then upwards:** objects and effects, vehicles, weapons, the computer's drivers, arenas, menus.
- **The libraries alongside** ([library-boundary.md](library-boundary.md)). The port calls them through a few functions in `library.c` and `graphics.c`, which is where the native ones go in.
- **More runs.** The reference runs reach 833 of the 1,120 routines, 70% of the bytes. What they never reach cannot be compared yet.
