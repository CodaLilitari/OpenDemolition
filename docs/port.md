# The port: the game's own code in C

Started 22 December 2026. This page is about replacing the recompiled game with code of our own, the [true port](roadmap.md#end-state-a-true-port) Andrei set as the goal. How a routine in C fits into the recompiled game, what it has to respect and how it is checked is the same for every game, and [Katana's page](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/port.md) has it. This one has what is Demolition's own.

Luxoflux's code is 1,120 routines, 439,388 bytes. Another 339 (34,868 bytes) are in the program too, but nothing leads to them. So far **331 routines, 75,176 bytes (17.1%), are C** in [`port/`](../port). `python3 -B tools/swd_port.py coverage` counts again.

| File | What it does | Routines |
| --- | --- | ---: |
| [`terrain.c`](../port/terrain.c) | The ground of an arena: loading it, how high and how steep it is, drawing it | 17 |
| [`water.c`](../port/water.c) | Water and lava: near the camera a net with waves on it, further off a strip across the screen | 4 |
| [`roads.c`](../port/roads.c) | Roads, which lie on the ground and are as light as it is there | 8 |
| [`sky.c`](../port/sky.c) | The sky behind everything, and the fog | 4 |
| [`lists.c`](../port/lists.c) | The lists and the tree that hold the things in an arena, messages to them, timers | 36 |
| [`objects.c`](../port/objects.c) | Things: making one from a kit, hanging it on another, where it is, deleting it | 63 |
| [`movement.c`](../port/movement.c) | How things move by themselves, from one record to the next | 19 |
| [`collision.c`](../port/collision.c) | What bumps into what, where, and what one can stand on | 18 |
| [`ways.c`](../port/ways.c) | How something finds its way over the map | 15 |
| [`damage.c`](../port/damage.c) | Strength, and what takes it away | 4 |
| [`files.c`](../port/files.c) | Numbers in the game's files | 3 |
| [`scene.c`](../port/scene.c) | Which things are in a view, how near they are, skins, shadows, the layers of a view | 15 |
| [`models.c`](../port/models.c) | Drawing a model: its points, the light on them, plain, textured and shiny parts, and what comes too near the eye | 34 |
| [`late.c`](../port/late.c) | The store for what can be seen through, sorted by nearness | 4 |
| [`flat.c`](../port/flat.c) | Rectangles, pictures and frames on the screen | 9 |
| [`text.c`](../port/text.c) | Text: letters, their colours and lines, how wide a text is, breaking it into lines, messages that are typed | 14 |
| [`maths.c`](../port/maths.c) | Vectors, angles and matrices | 55 |
| [`graphics.c`](../port/graphics.c) | The camera, the lights, describing polygons, sending strips of them through the store queues | 9 |
| [`library.c`](../port/library.c) | What the port calls in the libraries the game was linked with |  |

It is on in every player that is built from this source, and nothing about the game changes. It is faster: a frame played again takes 1.7 to 1.9 ms with it and 2.5 to 2.6 ms without, measured in turns on the cloud workspace during a battle on Tatooine.

## What the game's code is like

Demolition was written in C and compiled with GCC, so its routines are ordinary functions: up to four whole numbers in `r4` to `r7`, floats from `fr4` on, a result in `r0` or `fr0`. The interesting part is what they work on. `y` points down, a cell of the ground is one unit wide, and angles are 16 bits for a full turn.

| Address | In `port/` | What |
| --- | --- | --- |
| `0x8C1F6580` | `BLOCKS` | The map: 32 by 32 pointers to blocks of 64 by 64 cells, with a border around them. `struct block` and `struct ground` are in [`terrain.c`](../port/terrain.c), the bits of a cell's word in [`terrain.h`](../port/terrain.h). |
| `0x8C1F2AC0` | `GROUNDS` | The kinds of ground, 52 bytes each: texture, which way round it lies, holes, and more that the driving uses |
| `0x8C1F1A70` | `LIQUID` | The height of water or lava, 47.96875 minus the level the arena's file gives |
| `0x8C1E879C` | `WINDOW` | The part of the screen a player's view is drawn in, and how a point becomes a place there (`struct window`) |
| `0x8C20BF74`, `0x8C20C03C` | `CAMERA`, `VIEW_MATRIX` | From the camera to the world, and from the world to the picture |
| `0x8C1B8640` | `STRIPS` | Kamui's record of the frame being sent: where each of the five lists goes on, and the header made last (`struct strips`) |
| `0x8C0EB2A0` | `LATE` | The store in main memory for everything that can be seen through. It is kept in a tree by nearness and sent from far to near at the end of a frame ([`late.c`](../port/late.c)). |
| `0x8C1B7008` | `NEXT_ON_TOP` | How near the next flat thing on top of everything is. It grows all the time a frame is drawn. |
| `0x7C001000`, `0x7C002000` | | The operand cache as memory, 4 KB each, where the game puts the points it is working on |

**Things.** Everything that is not a part of the arena itself is an object: vehicles, shots, creatures, doors, signs. [`objects.h`](../port/objects.h) has what is known of one.

- It is made from a piece of a *kit*, which is what an `XOBF` in a file becomes ([containers.md](containers.md)): models, how they hang together, bounds, movements, sounds. An arena can have up to 32 kits (`KITS`, `0x8C2143C0`).
- Things hang on each other. Each has its axes and its place as its parent sees them, a first child and the next beside it.
- It has a *method*, a routine that gets messages: a tick, the beginning, a timer that is up, a contact, the end of a movement, being hurt. What it answers decides what goes on. This is where the game's own rules are, one method for each kind of thing.
- It is in a list of everything (`ALL`, `0x8C20C160`) or, if it stays where it is, in a tree that divides the map (`TREE`, `0x8C20C1D0`). Other lists have what is told about every tick (`0x8C20C20C`), what moves by itself (`0x8C214448`) and what has a timer (`0x8C20C124`).
- Its bounds are boxes and hulls in its own axes. Everything in the first list is tried with everything behind it there and with the tree. Both that touch are told, and where they touch is worked out only when a method asks for it.
- The map for finding ways is a tree of squares of its own (`0x8C214238`), with a value for how hard each is to cross.

The SH-4's second bank of floats holds the matrix that points are multiplied by, from one routine to the next. The game uses it in two ways. Moving vectors and matrices around is in [`maths.c`](../port/maths.c). To draw, it makes a matrix that gives a point's scale and distance along with its place on the screen: `lens` in [`graphics.h`](../port/graphics.h).

### Faults of the original, kept

The port does what the game did, faults included, or it could not be compared. These are known, and each could become an option later:

- **The sky** counts in words where everything else counts in bytes when it notes where its list goes on. The tile accelerator takes any place, so nothing shows.
- **Textured triangles that are cut at the near plane** get corners that are 12 too dark in red, because the compiler moved a correction of a pointer (`0x8C0BA22C`). A corner that has less than 12 becomes very red.
- **Water** takes the slopes at the edges of its net from whatever lies next to it in memory.
- **Roads** that come too near the eye are cut as if the picture were in the middle of the whole screen, which is wrong for two players.
- **A letter above the top edge** of its text sends the letter before it once more, in place of nothing.
- **A tab in a text** also moves the beginning of its lines.
- **Where two things touch** is looked for along three edges of a box. When one of them leads nowhere, the search goes on from where that one ended instead of from the corner.
- **The search for a way** has 1,024 steps to give out. Whenever it looks beyond the edge of the map, it loses one. And it measures how far its first step is from the goal with another one, which is all the same for the way it finds.

**What is known about the next ones.** Vehicles are objects of kind 2 with more behind them; most of what they do is between `0x8C07A2A0` and `0x8C0854A0`, and the computer's drivers begin at `0x8C07B4E0`. `0x8C08E6A0` makes a wreck or a fire of something that has no strength left. `0x8C0BE5C0` and `0x8C0BE680` begin and end a frame through Kamui, `0x8C0BE9A0` plays a movie, and `0x8C06C620` loads an arena, with a routine for each kind of piece in its file.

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

### What may not be C yet

**Whatever waits for something while frames go by.** Online a player goes back a few frames when a guess was wrong, and nothing can go back into the middle of a C function ([why](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/port.md#what-the-c-has-to-respect)). `runs` fails if a routine does that, and names it. So these stay recompiled:

- **Reading files** (`0x8C079480`, `0x8C079560`, `0x8C0795C0`, `0x8C079720`: chunks and kits) and everything that loads an arena or a menu with them. The four were C for an hour on 22 December, passed every comparison, and ended the first online match after eight seconds. They are in [commit 76431af](https://github.com/CodaLilitari/OpenDemolition/blob/76431af/port/files.c) and can come back when the native file library reads without waiting ([files.md](files.md)).
- **Menus and the main loop.** For these the game will have to run on a stack of its own that a checkpoint can keep. That is work in Katana, and nothing before it depends on it.

## What has been checked

22 December 2026, on Linux with GCC 13.3, in the [21 reference runs](startup.md):

| | Result |
| --- | --- |
| Calls compared with the original | 20,990,044 in 288 of the 331 routines and in four that have [gone again](#what-may-not-be-c-yet), 0 differences |
| Of those, with an interrupt or a timer in between | 3,241,264 |
| Calls that took another time | 0 |
| Memory written without marking its page | 0 |
| All 21 runs with the C and without | Every frame the same, at the same cycle, and the same sent to the graphics chip. |

**No run reaches the other 43, so they have not been compared.** Most are small, and near relatives of one that has been:

| File | Not compared |
| --- | --- |
| `lists.c` | `8C077760`, `8C077880`, `8C077900`, `8C0779C0`, `8C0783C0`, `8C0784A0`, `8C078500`, `8C078580`, `8C078B80`, `8C078C00` (looking for a thing in other ways), `8C078A80`, `8C079BA0` (giving a node back) |
| `objects.c` | `8C0732A0` (makes something else of an object), `8C073540`, `8C073D20`, `8C0742C0`, `8C074320` (stands something on the ground), `8C077C60`, `8C077D80` |
| `movement.c` | `8C072EC0` (tells an object that it has arrived), `8C072F40`, `8C072FA0`, `8C072FE0` (moves smoothly from now on) |
| `ways.c` | `8C07D580`, `8C07D6E0` (the map changes), `8C07D780`, `8C07D7E0` (look at every square and do nothing) |
| `maths.c` | `8C070A80`, `8C070B80`, `8C070CA0`, `8C070DC0`, `8C070E80`, `8C0BED60`, `8C0BF200` |
| `roads.c` | `8C0911E0` (what stands where roads meet), `8C091600`, `8C091700` (roads on ground that has changed) |
| `flat.c` | `8C0BDEC0`, `8C0BE180` (two ways to draw a rectangle) |
| Others | `8C058B00` (gives the ground back when an arena is left; `tests/test_port_ground.c` runs it on a made-up arena), `8C0565E0` (an upright line in a text), `8C08D060` (gives a shadow back), `8C0791E0` (the method of what nothing happens to) |

Online, in matches of 4,900 frames set up in the Online menu, with rollback, over a line that delays and loses packets, on one PC:

| Host | Guest | The C ran | Result |
| --- | --- | --- | --- |
| this source | this source | on both | The two games are the same at every frame (170 ms each way, give or take 80, 5% lost, and nothing at all for 300 ms every four seconds). |
| this source | v0.4.0 | on neither | Both have the game that v0.4.0 has in lockstep, at every frame (80 ms, give or take 25, 2% lost). |
| v0.4.0 | this source | on neither | The same |

Two players run the C only if both have the same port ([how they agree](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/port.md#online-play)). `last-run.log` says which it was. `--no-port` in `options.txt` turns it off.

What has not been tried: Windows and macOS, and a match between two PCs.

## What is left

- **Upwards:** vehicles, weapons, the computer's drivers, effects, arenas, menus. Everything the game draws during a match goes through `port/` now, so none of this has to talk to the graphics chip, and what all of it is made of is there too.
- **Five routines that handle the hardware themselves:** switching the cache's memory off for a movie and on again (`0x8C0BE4E0`, `0x8C0BE9A0`), starting the graphics (`0x8C0C0BC0`), the turning picture while the game loads (`0x8C0BFD20`), and reading back the frame on the screen (`0x8C057EC0`). They belong to the libraries that native code will replace.
- **The libraries alongside** ([library-boundary.md](library-boundary.md)). The port calls them through a few functions in `library.c` and `graphics.c`, which is where the native ones go in.
- **More runs.** The reference runs reach 833 of the 1,120 routines, 70% of the bytes. What they never reach cannot be compared yet.
