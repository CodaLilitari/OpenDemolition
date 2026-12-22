# The port: the game's own code in C

Started 22 December 2026. This page is about replacing the recompiled game with code of our own, the [true port](roadmap.md#end-state-a-true-port) Andrei set as the goal. How a routine in C fits into the recompiled game, what it has to respect and how it is checked is the same for every game, and [Katana's page](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/port.md) has it. This one has what is Demolition's own.

Luxoflux's code is 1,120 routines, 439,388 bytes. Another 339 (34,868 bytes) are in the program too, but nothing leads to them. So far **850 routines, 326,550 bytes (74.3%), are C** in [`port/`](../port). `python3 -B tools/swd_port.py coverage` counts again.

| File | What it does | Routines |
| --- | --- | ---: |
| **What is drawn** | | |
| [`terrain.c`](../port/terrain.c) | The ground of an arena: loading it, how high and how steep it is, drawing it | 18 |
| [`water.c`](../port/water.c) | Water and lava: near the camera a net with waves on it, further off a strip across the screen | 4 |
| [`roads.c`](../port/roads.c) | Roads, which lie on the ground and are as light as it is there, and what stands where they meet | 13 |
| [`sky.c`](../port/sky.c) | The sky behind everything, and the fog | 6 |
| [`scene.c`](../port/scene.c) | Which things are in a view, how near they are, skins, shadows, the layers of a view | 20 |
| [`models.c`](../port/models.c) | Drawing a model: its points, the light on them, plain, textured and shiny parts, and what comes too near the eye | 35 |
| [`late.c`](../port/late.c) | The store for what can be seen through, sorted by nearness | 4 |
| [`glare.c`](../port/glare.c) | The glare of a light one looks into | 6 |
| [`flat.c`](../port/flat.c) | Rectangles, pictures and frames on the screen | 9 |
| [`text.c`](../port/text.c) | Text: letters, their colours and lines, how wide a text is, breaking it into lines, messages that are typed | 18 |
| [`display.c`](../port/display.c) | What a player sees over the arena: bars and lamps, what is around, notes, the mark on a target, numbers that fly off | 14 |
| [`textures.c`](../port/textures.c) | Textures, palettes, and descriptions of polygons to begin with | 21 |
| [`graphics.c`](../port/graphics.c) | The camera, the lights, describing polygons, sending strips of them through the store queues | 10 |
| [`camera.c`](../port/camera.c) | Where the cameras go: behind a vehicle, around it, or along a way of their own | 12 |
| **The things in an arena** | | |
| [`lists.c`](../port/lists.c) | The lists and the tree that hold them, messages to them, timers | 37 |
| [`objects.c`](../port/objects.c) | Making one from a kit, hanging it on another, where it is, deleting it | 65 |
| [`movement.c`](../port/movement.c) | How they move by themselves, from one record to the next | 20 |
| [`collision.c`](../port/collision.c) | What bumps into what, where, and what one can stand on | 18 |
| [`curves.c`](../port/curves.c) | Curves, and what goes along one | 11 |
| [`ways.c`](../port/ways.c) | How something finds its way over the map | 21 |
| [`damage.c`](../port/damage.c) | Strength, and what takes it away | 4 |
| [`bursts.c`](../port/bursts.c) | What becomes of a thing without strength: its wreck, its fragments | 13 |
| [`effects.c`](../port/effects.c) | What lights up, bursts, burns and flies about | 29 |
| [`quake.c`](../port/quake.c) | What shakes the cameras | 3 |
| [`things.c`](../port/things.c) | What can be found: weapons, helpers, powers, and the crates that travel along routes | 17 |
| [`stations.c`](../port/stations.c) | The stations that fill up a shield or energy | 5 |
| [`droids.c`](../port/droids.c) | The droids that one can hunt | 3 |
| **Vehicles and weapons** | | |
| [`vehicles.c`](../port/vehicles.c) | What can happen to a vehicle: hits, its shield and energy, its last seconds, powers, aiming, firing | 40 |
| [`driving.c`](../port/driving.c) | How it drives: four springs on the ground, or two of a walker | 17 |
| [`forces.c`](../port/forces.c) | What pushes and turns it | 6 |
| [`drivers.c`](../port/drivers.c) | What the computer does with its vehicles | 12 |
| [`frozen.c`](../port/frozen.c) | A frozen one | 3 |
| [`shots.c`](../port/shots.c) | Shots, and the gun that every vehicle has | 8 |
| [`weapons.c`](../port/weapons.c) | What a weapon that can be picked up is made of | 2 |
| [`missiles.c`](../port/missiles.c) | Concussion Missiles | 6 |
| [`torpedoes.c`](../port/torpedoes.c) | Proton Torpedos, and their beam | 4 |
| [`detonators.c`](../port/detonators.c) | Thermal Detonators | 5 |
| [`tractor.c`](../port/tractor.c) | The Tractor Beam | 9 |
| [`helpers.c`](../port/helpers.c) | The helpers that can be picked up | 3 |
| **Each vehicle's own: how it drives, and its special** | | |
| [`modules.c`](../port/modules.c), [`gliding.c`](../port/gliding.c), [`walking.c`](../port/walking.c) | What several of these have in common. The game has a copy in each. | |
| [`landspeeder.c`](../port/landspeeder.c) | A row of rings: whom one hits is held in a bubble | 3 |
| [`boba_fett.c`](../port/boba_fett.c) | A rocket that steers to its target, and fire around the place where it bursts | 5 |
| [`at_st.c`](../port/at_st.c) | Six shells that bounce, lie there and burst | 5 |
| [`snowspeeder.c`](../port/snowspeeder.c) | A hook on a cable, which pulls somebody along and flings him away | 3 |
| [`swoop.c`](../port/swoop.c) | Something that jumps from one vehicle to the next and takes away what each has picked up | 5 |
| [`aat.c`](../port/aat.c) | A ball of energy that drags along whom it meets | 3 |
| [`skiff.c`](../port/skiff.c) | A fireball, straight ahead | 2 |
| [`podracer.c`](../port/podracer.c) | A field between its engines: it flies to its target by itself. Its cockpit swings behind it on two ropes. | 4 |
| [`stap.c`](../port/stap.c) | A beam: whom it gets to cannot do anything for a while | 4 |
| [`rancor.c`](../port/rancor.c) | Its hand, which lifts and throws somebody or strikes the ground | 4 |
| [`cloud_car.c`](../port/cloud_car.c) | A bomb that comes down on its target and freezes it | 4 |
| [`speeder_bike.c`](../port/speeder_bike.c) | A grenade that sets fire to somebody | 4 |
| [`sith_speeder.c`](../port/sith_speeder.c) | A lightsaber, which also sends shots back | 2 |
| **The arenas' own** | | |
| [`arenas.c`](../port/arenas.c) | What more than one of them has: ways from one place to another, walls, guns, animals, what most stations do | |
| [`desert.c`](../port/desert.c) | The Desert: the Bantha, the Sarlacc, the Sandcrawler, the way below the ground | 15 |
| [`hoth.c`](../port/hoth.c) | Hoth: snow, walkers, the probe droid, the base with its cannon, the Wampa | 19 |
| [`naboo.c`](../port/naboo.c) | Naboo: doves, gates that open in pairs, statues with a ball, the throne, the pawns on their board | 16 |
| [`death_star.c`](../port/death_star.c) | The Death Star: the great laser, TIE fighters, gun towers, tunnels, force fields | 27 |
| [`dagobah.c`](../port/dagobah.c) | Dagobah: the swamp and its creature, bats, roots, Yoda's dwelling | 16 |
| [`mos_eisley.c`](../port/mos_eisley.c) | Mos Eisley: gates, the hotel, the skyhopper, the cantina, two old engines | 17 |
| [`yavin.c`](../port/yavin.c) | Yavin 4: rain, the temple, its towers, the Sith lord, the golden orb | 13 |
| [`cloud_city.c`](../port/cloud_city.c) | Cloud City: the shaft, wind, gates, and the tower where one is frozen | 15 |
| **And below all that** | | |
| [`maths.c`](../port/maths.c) | Vectors, angles and matrices | 56 |
| [`sound.c`](../port/sound.c) | Which sounds get one of the chip's 64 voices, how loud each is and from which side | 30 |
| [`match.c`](../port/match.c) | A match as a whole: who is near, what a controller's motor does | 6 |
| [`stakes.c`](../port/stakes.c) | The odds in High Stakes | 2 |
| [`files.c`](../port/files.c) | Numbers in the game's files | 3 |
| [`nothing.c`](../port/nothing.c) | What the game still calls and what does nothing any more | 12 |
| [`library.c`](../port/library.c) | What the port calls in the libraries the game was linked with | 4 |

It is on in every player that is built from this source, and nothing about the game changes. It is faster: a frame played again takes 1.6 ms with it and 2.5 to 2.6 ms without, measured in turns on the cloud workspace during a battle on Tatooine. While a match runs, 17 of the game's own routines are still recompiled: the loop around it, the controllers, what happens at a vertical blank, and the music.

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
- It has a *method*, a routine that gets [messages](#messages): a tick, the beginning, a timer that is up, a contact, the end of a movement, being hurt. What it answers decides what goes on. This is where the game's own rules are, one method for each kind of thing.
- It is in a list of everything (`ALL`, `0x8C20C160`) or, if it stays where it is, in a tree that divides the map (`TREE`, `0x8C20C1D0`). Other lists have what is told about every tick (`0x8C20C20C`), what moves by itself (`0x8C214448`) and what has a timer (`0x8C20C124`).
- Its bounds are boxes and hulls in its own axes. Everything in the first list is tried with everything behind it there and with the tree. Both that touch are told, and where they touch is worked out only when a method asks for it.
- The map for finding ways is a tree of squares of its own (`0x8C214238`), with a value for how hard each is to cross.

**Vehicles** are objects with 264 bytes more behind them (`struct vehicle`, [`vehicles.h`](../port/vehicles.h)): how fast each is and how it spins, what its driver wants of it, its shield and energy, its weapon and helper, its camera, and the four points where it pushes itself off the ground. Whatever else a kind of vehicle needs comes behind that. A player's vehicle and one of the computer's differ only in who sets the wishes. Players have the numbers -1 to -4 as objects.

There are 13 of them (`which`): 0 Landspeeder, 1 Boba Fett with his jet pack, 2 AT-ST, 3 Snowspeeder, 4 Swoop, 5 AAT, 6 Desert Skiff, 7 Podracer, 8 STAP, 9 Rancor, 10 Cloud Car, 11 Speeder Bike, 12 Sith Speeder. Each has a module of its own in the game, with a method for the vehicle and one for each part of its special. The module says how large the vehicle is, how it gets ahead (on four springs, on two, gliding or walking) and what its special does; everything else is the same code for all.

**What moves along a route** (crates, walkers, the Bantha, boats, crawlers) goes over the curves of the arena's file step by step ([`curves.h`](../port/curves.h)). Three additions give the next place, and a step has the same length in time everywhere.

### Messages

A method is called with the object, a message and an argument. These are known ([`objects.h`](../port/objects.h)):

| | In `port/` | When |
| ---: | --- | --- |
| 0 | `TICK` | 60 times a second, for what is in the list of what is told. The argument is how many ticks went by. |
| 1 | `BEGIN` | The object has just been put into the arena. |
| 2 | `TIME_IS_UP` | Its timer has run out. |
| 3 | `TOUCHES` | Its bounds and another object's touch. The argument is a `struct contact`. |
| 4 | `END` | It is about to be deleted. |
| 5 | `REACHED` | Its movement, or that of a part of it, has come to an end or begins again. |
| 6, 7 | `HOW_LARGE`, `MAKE` | To a method, before there is an object: how many bytes it needs, and what else has to be got ready |
| 8 | `HURT` | Something takes so much of its strength. |
| 9 | `WRECKED` | With 0 it bursts, with 1 it has become what is left of it. |
| 10 | `SPECIAL` | The method's own. To an arena: a vehicle is on ground of a special kind. |
| 11 | `TAKEN` | A vehicle has picked it up. |
| 14 | `FIRE` | To a weapon |
| 16 | `IS_DRAWN` | To an arena: it draws what is no object. |
| 17 | `DESTROYED` | To the match's own method: an object has been shot away. |

An arena is an object too. It has nothing but a method.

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
- **The search for a way** has 1,024 steps to give out. Whenever it looks beyond the edge of the map, it loses one. It measures how far its first step is from the goal with another one, which is all the same for the way it finds. And the mark that says from where a point was reached is looked for in the wrong half of a word.
- **A flash of light** is never told how large it is. Whether one at the edge of the picture shows depends on what the last routine left in a register. The C takes 0.
- **A thing with a size of its own** has that cut to a whole number when it only turns.
- **What faces somewhere** gets a fourth word from the stack behind its three, and so would a picture in a file that is not aligned get its pixels.
- **A camera's flight** does not end by time but by which points are left, and one that shall turn along between two directions forgets how far they are apart.
- **In a demonstration** the search for the nearest opponent begins with player -1, and the search for any vehicle at all gives back none when it is the last one that fits.
- **Whoever hunts** draws two random numbers and does not use them.
- **Crates** look one table too far for how many curves their route has.
- **The Tractor Beam** looks for "frozen" among the flags of another word. A part of the torpedoes' beam takes a place from the stack if what it touches is no box, and works out a push that it never uses.
- **Hoth:** what falls from the sky always drifts to the same side. The probe droid looks for the nearest curve and begins at the first, and a walker stands at the first one for a tick. Only the first of the Wampa's caves is ever told that time goes by.
- **The Death Star:** the exhaust vent notes the smoke's first tick in itself. The great beam works out where it touches something and does not use it, and so does the creature on **Dagobah**. The tunnels look up what they hang on for nothing, and look for the way in on the way out.
- **The Desert:** the Bantha flees from shots and from a kind of thing that does not exist. The Sandcrawler works out where the ground under each of its wheels faces, and does not use it.
- **Gates** look for the example that the camera flies to without saying which object to leave out.
- **The Speeder Bike** keeps the address of its handlebars in the four bytes behind the memory that it has asked for.
- **The AAT's turret and the AT-ST's head** count as back in place at once when they had been turned to the left: nobody takes the absolute value of the angle.
- **The Snowspeeder's cable** flings whom it has caught at the vehicle with the lowest angle, and that is the one most to the left, not the one nearest to straight ahead.
- **Boba Fett's fire** ends when one flame is left, not none, and whoever burns in that one is not let go any more. This is read from the code and has not been seen in a match.
- **The STAP** forgets to clear which of its points are on the ground, so in the air it still counts as standing. Its beam works out a direction that nobody uses.
- **The Sith Speeder's lightsaber** writes where it has touched somebody over the message that said whom. So whoever it knows that of keeps his weapon.
- **The Podracer's cockpit** does not look whether the place of a contact was found.
- **The AT-ST** has a way of walking for when it is dead, which nothing asks for.

**What is known about the next ones.** `0x8C06C620` loads an arena, with a routine for each kind of piece in its file. The menus are 81 routines between `0x8C05F160` and `0x8C06B200`, one for each page, over a few that draw buttons and lists. `0x8C04EE40` sets a match up from what the menus chose, and `0x8C050B80` goes from the logos to the menus to a match and back. `0x8C0BE5C0` and `0x8C0BE680` begin and end a frame through Kamui, and `0x8C0BE9A0` plays a movie.

[`symbols/swd_us_v1.001-routines.csv`](../symbols/swd_us_v1.001-routines.csv) lists all 1,459 routines, their sizes and the names we have.

## Working on it

`BOOT` is your own `1ST_READ.BIN`, `DISC` your image, and `WORK` a folder outside the checkout.

1. **See what a stretch needs:** `python3 -B tools/swd_port.py list BOOT 8c058900 8c05a800`. Begin with routines that call nothing, or only what is C already.
2. **Read:** `python3 -B tools/swd_port.py read BOOT 8c058940`. What it prints is made from the game's code. Read it, never commit it.
3. **Write it in C** by what it does, with names of your own. `ENTER` and `SPEND` keep the time.
4. `python3 -B tools/swd_port.py table` after every change.
5. **Check:** `python3 -B tools/swd_port.py check BOOT DISC --work WORK --only 8c058940 --cases desert`, then everything, then `runs`.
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

22 December 2026, on Linux with GCC 13.3, in 65 runs: the [21 reference runs](startup.md), 29 whole matches ([`tools/port_runs.py`](../tools/port_runs.py)) with every kind of match, arena and vehicle, and 15 in which what hardly ever happens is made to happen ([`tools/port_calls.py`](../tools/port_calls.py)): each special at each kind of target, each weapon with each charge, and everything an arena has for itself driven into, shot at and destroyed.

| | Result |
| --- | --- |
| Calls compared with the original | 75,076,083, with 0 differences. 847 of the 850 routines were among them, 652 by themselves and the others inside those that call them. |
| Of those, with an interrupt or a timer in between | 6,662,081 |
| Calls that took another time | 0 |
| Memory written without marking its page | 0 |
| Lines of the port that these runs play | 19,258 of 19,830 (97%) |
| All 65 runs with the C and without | Every frame the same, at the same cycle, and the same sent to the graphics chip. |

**Three routines have not been compared,** because no run gets to them: `8C0565E0` (an upright line in a text), `8C0911E0` (what stands where roads meet) and `8C09D960` (a force field on the Death Star while it throws somebody). The lines that no run plays are mostly for what never happens, like a thing without a part that all of its kind have.

A whole check takes about two to three hours on two cores. While you work, `--cases` and `--only` make it short, and `--lines` says which lines of the C none of the chosen runs has played.

Online, in matches of 4,900 frames set up in the Online menu, with rollback, over a line that delays and loses packets, on one PC:

| Host | Guest | The C ran | Result |
| --- | --- | --- | --- |
| this source | this source | on both | The two games are the same at every frame (170 ms each way, give or take 80, 5% lost, and nothing at all for 300 ms every four seconds). |
| this source | v0.4.0 | on neither | Both have the game that v0.4.0 has in lockstep, at every frame (80 ms, give or take 25, 2% lost). |
| v0.4.0 | this source | on neither | The same |

Two players run the C only if both have the same port ([how they agree](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/port.md#online-play)). `last-run.log` says which it was. `--no-port` in `options.txt` turns it off.

What has not been tried: Windows and macOS, and a match between two PCs.

## What is left

- **Upwards:** the music (24 routines) and a few small things, then loading an arena (35 routines, 18 KB), which waits for the disc and needs the native file library first. Last the menus (81 routines, 49 KB), and what sets up a match and goes from one to the next (40 routines, 25 KB). These wait for frames, so they need the game on a stack of its own.
- **Five routines that handle the hardware themselves:** switching the cache's memory off for a movie and on again (`0x8C0BE4E0`, `0x8C0BE9A0`), starting the graphics (`0x8C0C0BC0`), the turning picture while the game loads (`0x8C0BFD20`), and reading back the frame on the screen (`0x8C057EC0`). They belong to the libraries that native code will replace.
- **The libraries alongside** ([library-boundary.md](library-boundary.md)). The port calls them through a few functions in `library.c` and `graphics.c`, which is where the native ones go in.
