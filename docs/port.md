# The port: the game's own code in C

Started 22 December 2026. This page is about replacing the recompiled game with code of our own, the [true port](roadmap.md#end-state-a-true-port) Andrei set as the goal. How a routine in C fits into the recompiled game, what it has to respect and how it is checked is the same for every game, and [Katana's page](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/port.md) has it. This one has what is Demolition's own.

The reachable part of Luxoflux’s game code covers 1,114 routines and 437,368 bytes. `python -B tools/swd_port.py coverage` counts 1,113 in [`port/`](../port) and one in [`native/swd_pad.c`](../native/swd_pad.c). The map also lists 345 routines outside that reachable set. The [179 library calls](libraries.md) and the [entry point](../native/swd_program.c) are C as well. See [native.md](native.md) for the default build.

| File | What it does | Routines |
| --- | --- | ---: |
| **What is drawn** | | |
| [`terrain.c`](../port/terrain.c) | The ground of an arena: loading it, how high and how steep it is, drawing it | 18 |
| [`water.c`](../port/water.c) | Water and lava: near the camera a net with waves on it, further off a strip across the screen | 4 |
| [`roads.c`](../port/roads.c) | Roads, which lie on the ground and are as light as it is there, and what stands where they meet | 13 |
| [`sky.c`](../port/sky.c) | The sky behind everything, and the fog | 6 |
| [`wide.c`](../port/wide.c) | [More of an arena](play.md#widescreen) at both sides, for a window that is wider than the console's picture | |
| [`own_view.c`](../port/own_view.c) | [One's own view](online.md#your-own-view) on the whole screen when playing online | |
| [`scene.c`](../port/scene.c) | Which things are in a view, how near they are, skins, shadows, the layers of a view | 20 |
| [`models.c`](../port/models.c) | Drawing a model: its points, the light on them, plain, textured and shiny parts, and what comes too near the eye | 38 |
| [`late.c`](../port/late.c) | The store for what can be seen through, sorted by nearness | 4 |
| [`glare.c`](../port/glare.c) | The glare of a light one looks into | 6 |
| [`flat.c`](../port/flat.c) | Rectangles, pictures and frames on the screen | 10 |
| [`text.c`](../port/text.c) | Text: letters, their colours and lines, how wide a text is, breaking it into lines, messages that are typed | 20 |
| [`display.c`](../port/display.c) | What a player sees over the arena: bars and lamps, what is around, notes, the mark on a target, numbers that fly off | 17 |
| [`textures.c`](../port/textures.c) | Textures, palettes, and descriptions of polygons to begin with | 21 |
| [`descriptions.c`](../port/descriptions.c) | How each kind of polygon is drawn | 1 |
| [`graphics.c`](../port/graphics.c) | The camera, the lights, describing polygons, sending strips of them through the store queues | 11 |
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
| **From the console's start to the end of a match** | | |
| [`start.c`](../port/start.c) | How the game starts on the console and how it leaves it | 7 |
| [`game.c`](../port/game.c) | The way from the logos to the menus, to a match and back, and what a match needs before it begins | 4 |
| [`play.c`](../port/play.c) | A frame of a match: what the players do, everything that moves by it, and the picture of it | 5 |
| [`pause.c`](../port/pause.c) | What stands on the screen while a match does not go on: the pause with its menu, how it ended, the next bets | 2 |
| [`results.c`](../port/results.c) | What is written there, who has won, the money, and which vehicles a player has earned | 4 |
| [`frame.c`](../port/frame.c) | From one frame to the next, and what the console does by itself meanwhile | 8 |
| [`screen.c`](../port/screen.c) | A picture from its beginning to its end, and how the last one leaves while the game loads | 11 |
| [`controllers.c`](../port/controllers.c) | The controllers: reading them, how each player has set them, and their motors | 12 |
| [`faster.c`](../port/faster.c) | Whether there is what a player has [faster than on the console](play.md#faster-than-the-console) | |
| **The menus** | | |
| [`pointer.c`](../port/pointer.c) | [The mouse in the menus](controls.md#the-menus), what Esc does, and names written with the keyboard | |
| [`menus.c`](../port/menus.c) | What comes before them, the room in which their pages hang, and which page follows which | 25 |
| [`page_main.c`](../port/page_main.c) | The main menu, and the lists of matches and of options behind its lines | 1 |
| [`page_arenas.c`](../port/page_arenas.c) | The pages with the arenas: where one is chosen, and the chart of a tournament | 5 |
| [`page_contestants.c`](../port/page_contestants.c) | Who drives what: for one player, for two, for up to four, who the opponents are, and the bets | 8 |
| [`page_options.c`](../port/page_options.c) | Difficulty, preferences and their secret names, controllers, audio, credits | 5 |
| [`page_profiles.c`](../port/page_profiles.c) | The players' names | 1 |
| [`page_records.c`](../port/page_records.c) | What each vehicle has won, with its driver's story and films, and the high scores | 2 |
| [`title.c`](../port/title.c) | The slogan with its film, and the title | 4 |
| [`windows.c`](../port/windows.c) | Windows with a question over all that | 6 |
| [`scroll.c`](../port/scroll.c) | A long text that moves up the screen | 6 |
| [`backdrops.c`](../port/backdrops.c) | The pictures behind the menus | 11 |
| [`profiles.c`](../port/profiles.c) | The profiles, and who takes part where in a match that is chosen in the menus | 9 |
| [`progress.c`](../port/progress.c) | The players' progress on a memory unit, as the menus ask for it | 14 |
| **From the disc, and to a memory unit** | | |
| [`loading.c`](../port/loading.c) | An arena, as it comes from its file | 21 |
| [`surface.c`](../port/surface.c) | Its colours and its ground | 6 |
| [`crossings.c`](../port/crossings.c) | Its net of roads | 10 |
| [`kits.c`](../port/kits.c) | Kits, as they come from a file | 2 |
| [`files.c`](../port/files.c) | The chunks that files are made of, and the kits in them | 7 |
| [`disc.c`](../port/disc.c) | Files on the disc, and what goes on while the game waits for one | 10 |
| [`saves.c`](../port/saves.c) | Memory units | 20 |
| [`movies.c`](../port/movies.c) | Films | 12 |
| [`music.c`](../port/music.c) | The music, which the drive plays like an audio CD | 8 |
| [`streams.c`](../port/streams.c) | Voices, which are read from the disc while they play | 17 |
| **And below all that** | | |
| [`maths.c`](../port/maths.c) | Vectors, angles and matrices | 56 |
| [`sound.c`](../port/sound.c) | Which sounds get one of the chip's 64 voices, how loud each is and from which side | 39 |
| [`match.c`](../port/match.c) | A match as a whole: who is near | 3 |
| [`stakes.c`](../port/stakes.c) | The odds in High Stakes | 2 |
| [`nothing.c`](../port/nothing.c) | What the game still calls and what does nothing any more | 13 |
| [`library.c`](../port/library.c) | What the port calls in the libraries the game was linked with | 4 |

It is on in every player that is built from this source, and the game plays as it did. In two places the original goes by what the last routine has left on the stack or in a register, and there the C [takes 0](#faults-of-the-original-kept). It is also a little faster. When online play goes back, a frame played again takes 1.6 ms instead of 1.9 on a slow machine. A checkpoint takes 0.21 ms instead of 0.14, because it also has the C's own stack and every page that the C which waits could still write to.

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
- **What glows** keeps a texture of its own that is only unlit, but not once the camera is so near that some of the model is cut off: then that part glows too.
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
- **Two who hunt droids and have caught the same number:** the one with less left of the vehicle is said to win.
- **Up to four players:** who has not decided last gets six seconds. Whether somebody has done something meanwhile is looked up for whoever the page looked at last for another reason.
- **The menus' colours** were to flicker, by a number from 0 to 1. It is kept as a whole number, so it is always 0.
- **Whether the sound is stereo** is saved with everything else, and loading does not use it.
- **A band of road** is measured without its last point, and against a width that nobody has set: the one of the band before, if nothing has been written over it. So the original takes some for wider than they are and draws them when they are out of view. The C begins with 0. In a drive of 4,300 frames through the Desert it sends the graphics chip 1,193 triangles fewer of 6.5 million, and pictures are the same. But from the first such band on, a game with the C and one with `--no-port` are not the same to the cycle.
- **An arena's lamps** are read from its file, and nothing asks for them.

**One fault is not kept.** The page for the controllers shows whether somebody's vibrates if there is a motor under the number 2, and that is the one in the first controller whoever is asked. The others' have 8, 14 and 20. Now that [every controller has one](controls.md#vibration), nobody else could turn his off. So the C looks for each player's own (`has_motor` in [`page_options.c`](../port/page_options.c)). For the first player both do the same.

**The rest of it.**

- **From power-on to a match and back** goes one loop (`0x8C050B80`, [`game.c`](../port/game.c)): the menus until a match is chosen, loading, the match, its results. `COMES_NEXT` (`0x8C0E5404`) says what follows: the films, the title, the menus, or the same match again. A match is what the menus have left in a `struct setting` ([`match.h`](../port/match.h)): one of 14 modes, an arena, and who takes part.
- **A frame of a match** ([`play.c`](../port/play.c)) goes by ticks, 60 a second and at most four at a time: the controllers, every object that is told about ticks, what touches what, the cameras, and then the picture of each player's view.
- **An arena's file** is a FORM of chunks in an order in which each finds what it needs ([`loading.c`](../port/loading.c)). Its objects are FORMs too: which piece of the arena's kit, where, and the name of the module that once held its method.
- **The menus are objects as well.** There is a room with a gate and four figures, and a camera that flies through it along recorded movements. At each of its places hangs a page, an object with a method that writes the page and looks at the controllers. A table at `0x8C0E8858` has the ten pages: method, place, the camera's way there and back. A page answers with a number, and `next_page` in [`menus.c`](../port/menus.c) makes the next one of that. Questions are not objects: while one is open, the room stands still behind it.
- **Reading from the disc** goes on in the background. The game asks over and over whether it is done, and meanwhile the turning picture, music and films go on ([`disc.c`](../port/disc.c)).

[`symbols/swd_us_v1.001-routines.csv`](../symbols/swd_us_v1.001-routines.csv) lists all 1,459 routines, their sizes and the names we have.

## Working on it

`BOOT` is your own `1ST_READ.BIN`, `DISC` your image, and `WORK` a folder outside the checkout.

1. **See what a stretch needs:** `python3 -B tools/swd_port.py list BOOT 8c058900 8c05a800`. Begin with routines that call nothing, or only what is C already.
2. **Read:** `python3 -B tools/swd_port.py read BOOT 8c058940`. What it prints is made from the game's code. Read it, never commit it.
3. **Write it in C** by what it does, with names of your own. `ENTER` and `SPEND` keep the time.
4. `python3 -B tools/swd_port.py table` after every change.
5. **Check:** `python3 -B tools/swd_port.py check BOOT DISC --work WORK --only 8c058940 --cases desert`, then everything, then `runs`.
6. `python3 -B -m unittest tests.test_port tests.test_native_build` need no disc.

Use [the native build command](play.md#build-and-run) for the player. Only when reproducing an earlier mixed comparison, the way to add the game routines to Katana’s boot-file command was

```sh
--overrides native/port-us-v1.001.csv $(printf -- '--native %s ' port/*.c)
```

The [clean-room rules](../AGENTS.md#clean-room-no-gpl-code) hold here too. Decompiled code does not come into this repository: a routine is written anew from what it does, in our own words and order wherever the result allows it.

### What goes on for many frames

The menus, the main loop and everything that reads a file run for as long as a player takes, or the disc. A C function that waits cannot be saved, and online a player goes back a few frames whenever a guess was wrong. So the game runs on [a stack of its own](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/state.md#c-that-waits), which a checkpoint keeps. That works on x86-64 and AArch64.

- **A saved state** is for another process as well, which has no such stack. It is made where the original could go on without the C: as any routine in C is entered from recompiled code, or where the C says so itself (`CAN_SAVE`, `CALL_FROM`). The main loop and the menus' loop do. Whoever loads one goes on in the original's two loops, and everything that they call is C.
- **Where the stack is matters for time.** The library that sends a polygon's description copies it to the store queues, and how long that takes depends on where on the stack it lies. So a routine says how much of the stack the original takes (`FRAME`), and `check` compares the stack pointer wherever a call leads there.

## What has been checked

For the [Windows comparison of the native player](native.md#verification), both sides used the same updated scripts. In [`stakes3`](../tools/port_runs.py), the CPU already had vehicle 2, so the driver chooses vehicle 0 to reach the match. Before calling `8C080720` in `stakes3`, `stakes4` or `replays`, it records the vehicle pointer and checks it is present. In [`specials1`](../tools/port_calls.py), the driver acts on each ring in the frame that creates it, before the ring can hit the ground. Arena and weapon tests allow 10,100 refreshes for loading and play, enough to reach their last scheduled actions at game frame 9,190. These are test inputs. The game has no such overrides during ordinary play.

On Linux with GCC 13.3, in 106 runs: the [21 reference runs](startup.md), 41 whole matches ([`tools/port_runs.py`](../tools/port_runs.py)) with every kind of match, arena and vehicle, 16 in which what hardly ever happens is made to happen ([`tools/port_calls.py`](../tools/port_calls.py)): each special at each kind of target, each weapon with each charge, and everything an arena has for itself driven into, shot at and destroyed. And 28 through the menus ([`tools/port_menus.py`](../tools/port_menus.py)): every page, a title that is left alone, films, and memory units that are new, damaged, full, not formatted or pulled out.

| | Result |
| --- | --- |
| The 281 routines written last, call by call in 54 runs (23 December) | 1,086,696 calls, 0 differences |
| The 850 before them, call by call in 65 runs (22 December) | 75,076,083 calls, 0 differences |
| All of them together, call by call in 24 runs (23 December) | 5,713,426 calls, 0 differences |
| All of them once more with four controllers, call by call in the first 64 of the 106 runs (23 December) | 56,156,044 calls, 0 differences, after one mistake was found and corrected (below) |
| Calls that took another time | 0 |
| Runs with the C and without, frame by frame | 101 of them the same at every frame, at the same cycle, and the same sent to the graphics chip, before there was a fourth controller. Since then 13 have been played again, all those with three and four players among them, with the same result. |
| Runs that go back eight frames at every ninth, all the way | 39 runs so far, each the same as without going back, and no page written that was not marked |

**What no run got to** were 23 routines: some that read kinds of chunks or objects that no arena on the disc has, what the libraries call with an error, the page for the bets of two players, a text over the title's picture, the dark veil of a screen saver, an upright line in a text (`8C0565E0`), what stands where roads meet (`8C0911E0`), a force field on the Death Star while it throws somebody (`8C09D960`), and a few that are a line or two long. Now one run calls most of them as the game would (`odds` in [`tools/port_calls.py`](../tools/port_calls.py)), and in `arena3`, `quits` and `stakes4` things happen that lead to the others. All 23 came out as the original's do.

A call is compared on its own, so those inside it are not looked at then: `check` picks them in turn. The menus' loop, the main loop and what else waits for frames cannot be compared that way at all, and are in the comparison frame by frame. So a mistake there shows in `runs` alone: after a film with text over it, the C gave back the memory of the menus' font file, which the original keeps, and only one run comes there. Since then all of them have been compared once more, for the game with four controllers. Coda finished that on 26 December, on Linux with GCC 15: 75,843,136 calls of 953 routines in all 106 runs, with no difference in what they did, how long they took or where on the stack they were, and no unmarked writes. A few more passes, for routines that are seldom called by themselves, were left out. Frame by frame it was done with the libraries in C as well ([libraries.md](libraries.md#how-it-is-compared)).

The one mistake that came up in this: a glowing vehicle that is partly cut off at the edge of the camera kept its own texture where the original lets it glow. It came up once in `vehicles1`, in one of 10,253 calls that were compared of the routine that draws what hangs on an object. While you work, `--cases` and `--only` make it short, and `--lines` says which lines of the C none of the chosen runs has played.

**Motors, for vibration.** Katana's controllers have none, so for a long time the C that runs them had only been compared with none there. Since 29 December three runs more (`motors1` to `motors3`) have one in every controller, for the original and for the C alike: [the comparison itself](../tools/swd_check.c) says so when the game asks. They are a battle of four players in Cloud City, the first player's page with the setting turned off, on and off again, and the way out to the console's menu, with some calls that run a motor in more ways than such a run does by itself. All 8,799 frames are the same, the strength of each motor among all else, and so are their 8,015 pictures. Of 13 deliberate faults in what the C does with motors they notice ten, and a run without motors one more. The other two are in how motors stop before the console is left. That is after the last frame, and `check` compares it.

**Earlier fallback tests.** Online, in matches of 4,900 frames set up in the Online menu, with rollback, over a line that delays and loses packets, on one PC:

| Host | Guest | The C ran | Result |
| --- | --- | --- | --- |
| this source | this source | on both | The two games are the same at every frame (170 ms each way, give or take 80, 5% lost, and nothing at all for 300 ms every four seconds). |
| this source | v0.4.0 | on neither | Both have the game that v0.4.0 has in lockstep, at every frame (80 ms, give or take 25, 2% lost). |
| v0.4.0 | this source | on neither | The same |

The earlier mixed build could agree to use translated code when ports differed. The standalone player requires the same native program at both ends. `--no-port` is rejected.

With the first 850 routines a match also ran on Andrei's PC (Windows 11, 22 December), and the two games were the same at every frame. What has not been tried: the other routines on Windows, macOS, and a match between two PCs.

## What is left

The native build retains the game’s original data layout, clock units and explicit waits. [The comparison record](native.md#verification) is the reference for future simplification. The table below is a historical survey of direct calls before library replacement.

**The libraries.** The first C game port still called 142 distinct routines by address. Including indirect calls and later survey work, the measured [library boundary](libraries.md) is 179 entries. All have C counterparts.

| Library | Routines | Called from |
| --- | ---: | --- |
| Kamui2 and what the graphics need around it | 36 | `start.c`, `screen.c`, `textures.c`, `descriptions.c`, `graphics.c`, `frame.c` |
| Sound | 21 | `sound.c`, `streams.c` |
| The disc and its music | 19 | `disc.c`, `music.c`, `start.c`. Once a frame `play.c` and the menus let it go on. |
| System: timers, interrupts, the cache, the clock | 19 | `start.c`, `frame.c` |
| CRI Sofdec: films | 13 | `movies.c` |
| Memory units | 12 | `saves.c`, `progress.c` |
| Controllers and their motors | 11 | `controllers.c`, `start.c` |
| The C library | 11 | everywhere: text, memory, random numbers. These can become the compiler's own. |

- The [file](files.md) and [save](saves.md) libraries were early replacements.
- The [native build](native.md) excludes the old device dispatcher, BIOS and sound register model.
- Timing remains intentional. Change waits only with evidence for the game paths affected.
