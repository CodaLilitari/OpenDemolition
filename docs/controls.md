# Controls: keyboard, mouse and gamepad

The mouse steers and its buttons fire, and in the menus you [point and click](#the-menus). Every key, mouse button and gamepad button [can be changed](#changing-them). [The layout](#the-layout) below is what you have to begin with. The measurements further down come from scripted runs and staged input on Linux on 15 December 2026.

## The layout

| To | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Accelerate | W or Up | D-pad up, or the bottom face button (A) |
| Brake | S or Down | D-pad down, or the left face button (X) |
| Steer | A and D, or Left and Right; or move the mouse | D-pad or left stick |
| Fire the laser | Left mouse button, Left Ctrl or E | Right trigger |
| Fire the weapon picked up | Right mouse button, Left Shift or Q | Left trigger |
| Choose a target | Mouse wheel, middle button, F or K | Right face button (B) |
| Look behind (while held) | R or I | Top face button (Y) |
| Go on in the menus | Left click, Space or J (A), Enter (Start) | A, Start |
| Go back in the menus | Right click, Esc, F or K (B) | B |
| Move through the menus | The mouse, W A S D or the arrow keys | D-pad or stick |
| Pause | Esc or Enter | Start |

The window's own keys are the same everywhere: F10 lets go of the mouse or takes it again, F11 is full screen, F12 saves the frame, and holding Tab runs fast. F8 changes between your own view and the split screen when you [play online](online.md#your-own-view), on main after v0.6.0, unless your `controls.txt` uses that key.

- **Every gamepad connected plays.** It does not matter which one the system lists first, and one can be plugged in after the game has started.
- **The mouse is held by the window** in a match, because it steers. In the menus, the pause menu included, there is an arrow. F10 gives the pointer back at any time.
- **Esc** pauses a match, and pressed again it goes on. In the menus it goes back a page, and in the main menu and on the title it ends the game.

## The menus

*On main, after v0.6.0.* The game's menus were made for a pad. With a mouse you use them as you would expect on a PC:

- **Point at something to choose it, and click to take it.** This goes for every line, for the answers in a window, for the vehicles in the tournament chart, and for `accept` and `back` at the bottom of a page.
- **What can be changed** goes back when you click on its left half and on when you click on its right: options, opponents, bets, the music in the pause menu. A volume changes for as long as you hold the button. An arena and a vehicle fill the page. There the left and the right part go to the next one, and a click in the middle takes the one that you see.
- **The wheel** goes through lines, arenas and vehicles, and turns a bet up or down.
- **The right button** goes back.
- **Names can be written.** When you make a player profile, or enter a passcode in the preferences, type it on the keyboard. Backspace takes a letter back and Enter accepts. The arrow keys and a click move the cursor.
- **With several players** everybody has a part of the page to choose a vehicle in, and the mouse works in the part of whoever has it. The other menus are for all. Online, player 1 chooses by pointing, and the others only by clicking, so that nobody takes a line away by moving past it.

The arrow goes away when it has not moved for three seconds.

**It presses the controller's buttons for you**, one after the other. When you point at the fifth line it goes down four times, as you would with a pad. So the game itself does nothing that it did not do before, and it works online whatever the others play with. [`pointer.h`](../port/pointer.h) has the idea. Only the letters of a name do not go that way, but nobody is online when a profile is made. For a passcode online, use the arrow keys.

**In v0.6.0 and in [the recompiled game](play.md#the-recompiled-game)** the mouse is held in the menus as well, and Esc quits from anywhere. Only the pages of [Online](online.md#in-game-online-menu) can be pointed at in both games. A flick of the mouse of about 120 counts goes left or right there, because it moves the stick, which the menus take for the direction pad.

## Changing them

*On main, after v0.6.0.* Choose **Controls** in [the start window](play.md#the-start-window), **OpenDemolition-Setup**.

[![The page for the controls: twelve actions with a field each for two keys, the mouse and the gamepad, then mouse steering, vibration and who plays here](screenshots/start-controls.png)](screenshots/start-controls.png)

1. **Choose a field**, then press the key, the mouse button or the gamepad button that you want there. The wheel counts as one, both ways. Esc leaves the field as it was, and a right click, or Delete, empties it.
2. **What did something else before no longer does**, and the line below says what that was. So nothing ever does two things by accident.
3. **Mouse steering** is how far the vehicle turns when you move the mouse. 5 is the usual speed, and before 1 there is Off. **Vibration** is [how strongly your gamepad shakes](#vibration). **Players here** says who plays [on this computer](#two-players), which counts from the next start of the game.

Everything is saved at once. **You can do this while the game runs**: click on its window again, and the new controls are there. **Usual controls** brings the layout below back, and keeps what you had as `controls-before.txt`.

For a gamepad's stick, push it: it then steers as far as you push it, beside the button in the same field. The buttons are called what is written on the gamepad that you have connected.

**The file behind it** is `controls.txt` beside the program, which **Open the file** opens. The page changes only the lines that you change, so your own notes stay, and a few things can only be written there: a third key, the wheel's two directions one by one, [the finer settings of the mouse](#the-mouse). [Katana's guide](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/input.md#a-bindings-file) has the form. If there is a mistake in the file, the page and the game say in which line.

**If you built the player yourself**, `controls.txt` is in your **player folder**, which [Setup.pyw](play.md#reopen-setup) shows, and an editor is the way to change it for now. For a manual build, pass `--bindings play/controls.txt` or the path to your own copy. `python -B katana-recomp/tools/bindings.py "PATH_TO_CONTROLS_FILE"` checks one from the source folder and prints the table that it makes.

## What the game does with its controller

Read from the code and then measured in the Desert level on the baseline: each control held from frame 4000 to 4350 of the scripted run, with the car's position, its facing, the camera and the sound effects started compared against the same run with nothing held.

| Control | Effect | How it shows |
| --- | --- | --- |
| D-pad up | accelerates | 73 units travelled against 13 |
| A | the same as D-pad up | the same path to the last digit |
| D-pad down | brakes | the car stops within a few frames and stays stopped while it is held |
| X | the same as D-pad down | the same path |
| Stick or D-pad, left and right | steers | see below |
| Stick, up and down | nothing in a level | the same path as nothing held |
| Y | looks behind while held | the camera is on the other side of the car during the hold and back after |
| Right trigger | fires the laser, when a target is in view | five to seven more sound effects started than the same turn without it; with no target in view, none |
| Left trigger | nothing measurable | the published controls give it the picked-up weapon, and the script picks none up |
| B | nothing measurable | the published controls give it the choice of target |

- **The last two rows are not confirmed here.** They follow the game's default layout as players have written it down. Our scripts never hold a pickup, and the target changes by itself as cars come into view.
- **The triggers reach the game as buttons.** The library sets a bit of the button word for each trigger, and the game turns those into two bits of its own (`0x8C04D8C0`). Whether it also uses how far a trigger is pulled has not been checked. The mouse buttons pull a trigger all the way.
- **The stick is the direction pad in the menus.** The game sets direction bits from the stick once it is past 64 either way (`0x8C053FE0`). At the memory-unit prompt stick-left reached the same screens, with the same counts of calls, as D-pad left. In a level, stick up and down do nothing.
- **The game reads four controllers.** `0x8C04D740` copies ports A to D every vertical blank. It offers 2 PLAYER GAMES only when a controller answers in port B ([two players](#two-players)).

## Steering

**The game turns as the cube of the stick.** Turning rate while accelerating from rest, against how far the stick is from its centre (127 is the end):

| Stick | 12 | 16 | 24 | 32 | 40 | 48 | 56 | 64 | 72 | 80 | 84 | 88 | 96 to 127 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Degrees a frame | 0 | 0.02 | 0.06 | 0.16 | 0.33 | 0.59 | 0.94 | 1.40 | 2.02 | 2.78 | 3.23 | 3.63 | 3.63 |
| (stick ÷ 88)³ × 3.63 | 0.01 | 0.02 | 0.07 | 0.17 | 0.34 | 0.59 | 0.94 | 1.40 | 1.99 | 2.73 | 3.16 | 3.63 | |

- Nothing happens up to 12, the cube fits within 3% from 40 to 88 (below 40 the car turns a little less, and was still gaining when the run ended), and from 88 on the car turns its fastest. So the last third of the stick's travel does nothing more, and half the stick gives two fifths of the turn (a quarter of it, less than a twentieth).
- D-pad left and right steer like the stick at its end.
- A car turns on the spot. Standing, full lock is 3.58 degrees a frame, 215 degrees a second. At speed it is faster: 4.1 to 4.8 degrees a frame by the direction of travel.

**The car takes time to follow the stick.** With the stick pushed to its end on one frame, a standing car's facing first moves 8 frames later on the baseline and reaches its full rate about 18 frames after that. When the stick is let go the car keeps turning for about half a second more. Sixty frames of full lock turned 199 degrees, 93% of sixty times the full rate, so a long push adds up nearly right. A short one does not: ten frames of full lock while driving turned the car's path 14 to 16 degrees, where ten times the full rate is 36 or more.

### The game acts on old readings

Four of those 8 frames are not the car. They are the age of the controller reading the game is acting on, and that age is an accident of loading.

- **How it works.** The game copies the controller state into a ring of eight snapshots every vertical blank (`0x8C04D740`), and its own loop takes one out per pass (`0x8C04D820`). The reader moves on by one each time unless that would reach the writer. So it only catches up when the loop runs more often than the blank, which it never does for long.
- **What follows.** While a level loads, the blank keeps writing and nothing reads. The writer goes round the ring many times, and when play starts the reader is wherever that left it: from zero to seven blanks behind, and it stays there for the level.
- **Measured.** On the baseline the menus are played on readings one blank old and the Desert level on readings four old (all 785 reads from frame 3865 to the end of the run). With the [native file library](files.md), which starts up 21,715 cycles sooner, the menus are the same and the level is played on readings one old. With [instant reads](files.md#instant-reads) as well (a script that follows the screens, the baseline's seed), it is one old with stretches of two: now and then the loop misses a blank, and later it catches up. A function at `0x8C04D860` that would bring the reader level with the writer is not called on the way there.

| Build | Readings are | Facing first moves after | 10 degrees turned after |
| --- | --- | --- | --- |
| Baseline | 4 blanks old | 8 frames | 20 frames |
| Native file library | 1 old | 5 frames | 17 frames |
| Native file library and `native/swd_pad.c` | the newest | 4 frames | 16 frames |

**In v0.3.x** the player runs the game's own reader. Logged at every pass over five seconds of battle (300 passes up to frame 4,200, each arena by its scripted route, on Linux on 21 December), the readings it acted on were

| Arena | Age of the readings |
| --- | --- |
| Desert (Tatooine) | 4 blanks, 67 ms, at every pass |
| Hoth | 2 blanks, 1 at a tenth of the passes |
| Death Star | 2 blanks |
| Mos Eisley | 1 blank, 2 at a quarter of the passes |
| Yavin 4, Cloud City | 1 blank, now and then 2 |
| Naboo, Dagobah | 1 blank |

Another route through the menus, or another choice there, can leave another number. (The table in v0.3.1's copy of this page gave one less everywhere. It was read out of save states, and the index kept there is the reading the game takes next.)

**From v0.4.0 the player gives the game the newest reading at every pass.** [`native/swd_pad.c`](../native/swd_pad.c) stands in for the reader, through [`native/pad-us-v1.001.csv`](../native/pad-us-v1.001.csv), and what a player does reaches the game on its next pass, however long loading took. Logged the same way, every reading was the newest in all eight arenas.

- **No press is lost.** Now and then a pass takes longer than a blank: 85 times in those eight runs, most of them in menus and while loading, up to seven blanks at once. The readings before the newest are then skipped. A button pressed and let go within them, or a trigger pulled and let go, is handed on with the newest, and is let go on the pass after. [`tests/test_pad_reader.c`](../tests/test_pad_reader.c) holds the reader against a model of the game's own ring: of 650,000 presses at random, 95,000 were over before the game looked, and every one arrived once.
- **Online**, the players [agree on controller behavior](../native/swd_features.h) when they connect. Everyone needs the [same version](online.md). v0.4.0 players could use the original reader to join v0.3.x.
- **Alone, the PC reads the controls later, too.** The player used to read them and then wait until it was time for the frame, most of a frame on a quick PC. Since [Katana a6cabf3](https://github.com/CodaLilitari/katana-recomp/commit/a6cabf3) it reads them after that wait: measured on Linux, 11 ms sooner in the game. Online it still reads them first and sends them at once, because they have a line to travel.
- **Original input timing.** In the native build, `--classic` or `SWD_FRESH_INPUT=0` selects the C implementation of the original reader. Headless runs use that timing by default. Set `SWD_FRESH_INPUT=1` to request the newest reading. The [separate reference](play.md#recompiled-reference) uses the game’s original reader.

Whether a console played this way cannot be told from here. The code is the game's own and the arithmetic does not depend on our runtime, but how many blanks pass during a load on real hardware decides the number, and that we have not measured.

## The mouse

`play/controls.txt` sets `mouse-steer = turn`: moving the mouse asks for an amount of turning, and the car should turn that much however fast the mouse moved. Three settings make that work for this game, and each was measured with the car standing: modelled mouse movement was turned into stick positions by the same code the play build runs, fed to the game frame by frame, and the turn read from the car's own facing.

| Mouse movement | Asked | Stick as it comes (`mouse-ease 1`) | Over half a second (`mouse-ease 0.1`) | The same without undoing the cube |
| --- | --- | --- | --- | --- |
| 30 counts in 2 frames | 3.6° | 0.8° (22%) | 3.3° (91%) | 0.0° |
| 60 in 2 | 7.2° | 0.8° (11%) | 6.7° (93%) | |
| 120 in 4 | 14.3° | 2.7° (19%) | 13.7° (96%) | 1.8° (12%) |
| 240 in 4 | 28.6° | 9.6° (34%) | 23.7° (83%) | |
| 480 in 8 | 57.3° | 35.5° (62%) | 45.6° (80%) | 40.9° (71%) |
| 120 in 20 | 14.3° | 13.8° (96%) | 14.2° (99%) | |
| 240 in 60 | 28.6° | 29.0° (101%) | 28.8° (100%) | 0.6° (2%) |
| 960 in 30 | 114.6° | 94.8° (83%) | 117.1° (102%) | |

- **`mouse-power = 3` and `mouse-full = 88` undo the cube.** Without them a slow movement of the mouse does nothing at all (last column), because a small push on the stick turns the car by its cube.
- **`mouse-ease = 0.1` spreads a flick over about half a second.** Handed over at once, a flick is a frame or two of full lock, which the car hardly follows (third column). Given a tenth of what is owed each frame, the turn comes out between 80% and 102% of what was asked across all eight movements.
- **It costs time.** With `mouse-ease 0.1` nine tenths of the turn of the five flicks is done 36 to 46 frames after the mouse starts moving, on the baseline's four-blank-old readings. `0.14` was quicker by 4 or 5 frames and `0.2` by 6 to 8, and both were less faithful: 71% to 101%, and 59% to 101%.
- **The stick settles slowly.** Each frame gives a tenth of what is still owed, so the share never quite reaches zero. For a second or two after a flick the stick sits a few steps off centre, inside the game's dead zone, where it does nothing. `KR_LOG_INPUT` shows every one of those steps.
- **`mouse-turn = 30`** is the feel and is a guess: 30 counts ask for one frame of full turning, about 0.12 degrees a count with the car standing. A smaller number turns further for the same movement.

A moving car turns faster than a standing one, by the game's own rules, so the same movement turns further at speed. `mouse-steer = wheel` is the other way to steer, where the mouse is a wheel that stays where it is put; the toolkit's page has its settings.

## Vibration

**Since v0.6.0.** Nobody has tried it with a real gamepad yet, so please [tell us](https://github.com/CodaLilitari/OpenDemolition/issues) how it feels.

The console had a vibration pack for its controller, and the game knows what to do with one. It runs the motor when a shot, a bomb or another vehicle hits yours, when you drive into something, with some of the special weapons, and where an arena gets hold of you. Now your gamepad shakes, if it is what you play with: [the one that you used last](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/input.md#vibration). While you use the keyboard and the mouse, none does.

- **To turn it off**, choose **OPTIONS → CONTROLLERS** in the game's main menu, then your player, and go down to **Vibration**. Left and right change it, A accepts. The game keeps that in its [save](saves.md), with the other settings.
- **To make it weaker**, choose **Vibration** on [the page for the controls](#changing-them), or write `pad-vibration = 0.5` for half as strong into your `controls.txt`. 0 turns it off there, too. This is only about your own gamepad, so it can be something else for everybody online.
- **Everybody has a motor.** The game's own page showed that choice to the first player alone, as it looks for the number of the first controller's motor whoever is asked. Here all four can choose. It is the one thing in which this part goes another way than the original. A headless run has no motors, so that the recorded checks stay as they are. With `SWD_MOTORS=1` it has them, and then its [fingerprints](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/state.md#fingerprints) are the player's.
- **How strongly it runs** the game works out at every vertical blank, in seven steps ([`port/controllers.c`](../port/controllers.c)), and [`native/swd_pad.c`](../native/swd_pad.c) tells the window. The game does the same whether there is a gamepad or not, so a match online stays in step.

## Two players

In the [in-game Online menu](online.md#in-game-online-menu), use the D-pad, left stick or arrow keys to move. A or Enter accepts. B or Esc goes back. Type an IPv4 address without the port, or press A on the field and adjust each digit with the D-pad. Delete clears a field. Backspace removes the last character. Leave the Input Delay at four frames to start.

**Playing on two PCs?** Follow the [online instructions](../README.md#play-online). The network session assigns Player 2 automatically. These settings are for sharing one computer.

To make **2 PLAYER GAMES** available locally, choose **Controls** in the start window and say under **Players here** who plays, then start the game again (on main, after v0.6.0). In v0.6.0, and in a player that you built yourself, close the game and remove the `#` before `players = 2` near the end of the active `controls.txt`. For two gamepads, also add `pads = A B` on its own line. Save the file and start the game again.

| In `controls.txt` | Player 1 | Player 2 |
| --- | --- | --- |
| `players = 2` | the keyboard and mouse | every gamepad |
| `players = 2` and `pads = A B` | the first gamepad, and the keyboard and mouse | the second gamepad |

Check `last-run.log` in the player folder for each gamepad's assigned port, for example `gamepad 1, port B: …`. Gamepads are numbered in the order they are found, and one pulled out and plugged back in keeps its number. Katana's [input page](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/input.md#two-to-four-players) has the rest.

**Checked in the game, without a display, on 15 December 2026.** The route went through 2 PLAYER GAMES, Battle Versus on Tatooine and a contestant each, Wade Vox's X-34 Landspeeder for player one and Boba Fett's rocket pack for player two. In the battle, player two flew, steered right and then left, and fired, while player one sat still. It ran twice: once as a controller script that names port B, and once as live input, with key presses for player one and an SDL gamepad for player two through `players = 2`. The 31 frames saved from each run were the same, byte for byte, and in them only player two's half moves: across the Dune Sea, past the bones and into the huts. [The README's two-player picture](screenshots/README.md) is one of those frames.

## Three and four players

**MULTI PLAYER GAMES** has one kind of match, a battle of three or four players against each other. The game offers it when at least three controllers are plugged in. **Players here** goes up to four. In `controls.txt`, `players = 3` or `players = 4` does what `players = 2` does for two:

| In `controls.txt` | Player 1 | Player 2 | Player 3 | Player 4 |
| --- | --- | --- | --- | --- |
| `players = 4` | the keyboard and mouse | the first gamepad | the second | the third |
| `players = 4` and `pads = A B C D` | the first gamepad, and the keyboard and mouse | the second gamepad | the third | the fourth |

The screen is cut into four. With three players the last quarter has a picture with the game's name. The console draws such a match at 30 pictures a second, because every one is drawn in two halves, and two views one above the other as well. So do v0.6.0 and older. On main, after v0.6.0, there are 60. [Online](online.md#in-game-online-menu), a match for three or four is set up by its host with **PLAYERS**. There everybody sees [their own view](online.md#your-own-view) on main, after v0.6.0, and all four views before that.

Builds up to v0.4.0 cannot do it: the game never asked for the fourth controller, and each picture showed one half of the screen only ([why](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/maple.md#the-fourth-controller)).

**Checked without a display on 23 December 2026**: whole matches of three and of four with a controller script, in four arenas, and a page of the menus on which one player goes back, three decide and the fourth lets his six seconds go by ([port.md](port.md#what-has-been-checked)). Nobody has played one with real gamepads.

## How it was checked

- **The bindings.** Katana's own tests cover the table, the file format and both ways of steering, and stage input through SDL ([its account](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/input.md#how-it-is-checked)). `tests/test_controls.py` here checks that `play/controls.txt` reads without complaint and binds what the table at the top says.
- **The menus.** On 30 December 2026 all their pages were gone through with staged mouse events, from the title into matches of every kind and out again. A match online between two windows, each used with a mouse alone, was the same game in both for all 3,410 frames. A real pointer moved by a program did the first pages in a 16:9 window on Linux. `tests/test_pointer.py` covers what is pressed when, with up to 16 readings of delay as online, and 86 deliberate faults each make it fail. **Nobody has used it with their own hand yet.**
- **In the game.** The play build was run without a display through the logos and menus into the Desert level twice: once with the controller script the startup cases use, and once with the same presses staged as key presses, mouse movement and mouse buttons through `play/controls.txt`. [play.md](play.md#input) has what was compared.
- **The measurements** on this page are from the trace build on Linux (GCC 13.3), each control or stick position its own run of the `frames` case. Controller scripts gained a field for the stick and triggers to make them possible ([Katana's maple.md](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/maple.md#headless-input)).

- **Vibration.** The recompiled original and the C played three runs with a motor in every controller: a battle of four, the game's own page for the setting, and the way out to the console's menu, before which all motors have to stop. They were [the same at every frame](port.md#what-has-been-checked), the strength of each motor included. What the window makes of it is tested with SDL's virtual gamepads, [alone, for two players and online](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/input.md#how-it-is-checked).

## Not done

- **A person playing it**, on Windows, with a real mouse and a real gamepad.
- **Two people on one keyboard.** The keyboard plays one player; the second needs a gamepad.
- **Vibration on a real gamepad.** Nobody has felt [it](#vibration) yet.
- **Steering that does not go through the stick.** The mouse here can only do what a stick can. Turning the car by the mouse directly would mean standing in for the game's own steering code, which is a different piece of work.
- **The left trigger and B**, confirmed by a run that picks a weapon up and one that cycles targets.
