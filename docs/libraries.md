# The libraries in C

The game's own code is [all in C](port.md). What is still recompiled are the libraries that it was linked with, and this page is about replacing those. That happens on the branch `native`. The [boundary page](library-boundary.md) has the survey that came before, and [Katana's page about ports](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/port.md#the-libraries) says how it works: `PORT` at a routine's address, C that does what the routine was for, and whole runs compared frame by frame on a clock that goes by frames.

The game calls 179 routines of its libraries ([the list](../symbols/swd_us_v1.001-library.csv)), some through a pointer. **Since 23 December 2026 all of them are in C.** Two things are still recompiled: the console's start-up code at `0x8C010000`, and the controller reader at `0x8C04D820`, which [`native/swd_pad.c`](../native/swd_pad.c) replaces in a player. No player is built with these libraries yet ([what is left](#what-is-left)).

| File | Stands for | Works with |
| --- | --- | --- |
| [`library.c`](../port/library.c), [`texts.c`](../port/texts.c), [`memory.c`](../port/memory.c) | The C library, the compiler's own routines and the heap. Compared call by call | Nothing |
| [`console_disc.c`](../port/console_disc.c) | Files on the disc and the drive | `kr_files.h` |
| [`console_units.c`](../port/console_units.c) | Memory units | `kr_backup.h` |
| [`console_pads.c`](../port/console_pads.c) | Controllers | `kr_maple.h` |
| [`console_sound.c`](../port/console_sound.c) | Sounds, streams, and the driver on the sound chip | `kr_voice.h` |
| [`console_films.c`](../port/console_films.c) | CRI's Sofdec: films | `kr_film.h`, `kr_voice.h` |
| [`console_picture.c`](../port/console_picture.c) | Kamui2: textures, lists and pictures | `kr_picture.h` |
| [`console.c`](../port/console.c) | The console's system: what happens at each vertical blank, the clock, the settings, the way out | `kr_console.h` |

At first each does exactly what the library did, down to the frame in which something ends. That is how one knows that it is right. What the library did only for its own sake is marked in the code, to be dropped once everything is native.

## How it is compared

```sh
python3 -B tools/swd_port.py runs BOOT DISC --work ../dc-work/native --define KR_FRAME_CLOCK --cases logos,films,desert,battle1
```

Both runs are on the clock by frames, one with everything recompiled and one with the C, and at every frame the whole main memory has to be the same but for what only the libraries know (`library_memory` in [`tools/swd_port.py`](../tools/swd_port.py)). Pictures are compared as well: what was sent for each, what holds for all of it, its palettes, and now and then all textures (`textures` in the script, [`KR_PICTURES`](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/headless.md#repeat-a-guest-time-checkpoint)).

On 23 December 2026:

- **With everything but pictures and the system:** `logos`, `films`, `select`, `desert`, `menu1`, `menu5`, `four0`, `battle1`, `replays`, `stakes1`, `hunt0`, `cooperative7`, `naboo`, `steer`, `options1`, `options2`, `quits` and `odds`, 105,245 frames, all the same.
- **With everything in the table:** `logos`, `select`, `desert`, `menu1`, `four0` and `battle1`, 32,157 frames and 30,111 pictures, all the same.
- **`films`** has the same 3,457 frames. Its 1,122 pictures differ in one thing, from the 583rd on: the colour behind everything, which is black in the C and stays at the slogan's dark grey in the original. The game does ask for black there (`swd_fill_behind` in `title.c`). Why the original keeps the grey is not known yet. Most likely it takes a new colour along with one picture only, and that one was never drawn.
- **`replays`** is the same up to frame 5757. The next one begins one vertical blank later in the original. Its pictures are the same.

**What makes `replays` differ:** when several pictures are begun at the same moment, the original waits for a free place in a loop, and on the clock by frames each turn of it costs a scan line. So some of its pictures begin two lines (12,698 cycles) later than the C's: number 1, 2, 576, 1440 and 1442 in `logos`. After a long load that can be on the other side of a blank. It is an effect of that clock, and nothing that a player would see. The same two turns could be taken in `console_picture.c` for the comparison.

Runs with memory units differ by design, since a unit is written at once: of those only what is on the units in the end can be compared, which the tool cannot do by itself yet.

## Films

Demolition has 24 films: three logos, the intro, and an ending for each driver who loses or wins. They are MPEG-1 with ADX sound, 320 pixels wide and 480, 240 or 208 high.

The game's own loop for a film ([`movies.c`](../port/movies.c)) asks the library for each picture that it draws, and at every step the library does a little. What the original does when, measured in the runs `logos` and `films` and with twenty other films put in the logos' place:

- The library needs four turns of the loop before it shows anything. In the fifth the first picture is drawn and the sound begins. Before that it keeps the CPU from the game twice, until the second blank in the first turn and until the next one in the second.
- From then on the picture is due whose time has already begun a while ago: number (*blanks × pictures a second* − 1) ÷ 60, rounded down and counted from 0. So at 30 pictures a second the first is shown for three blanks and every other for two. It goes into the one of two textures that was not drawn last.
- The film is over at the first blank at which all pictures have had their time and more samples have been heard than there are, rounded down to sixteen. The game hears of it one picture later. This fits all 24 films, including four that would be a picture shorter with "as many" in place of "more".
- A film of half the screen's size is shown twice as large, without the outermost half pixel, and any other fills the screen. The texture is made a little darker (`E0E0E0`) and black a little lighter (`060606`).
- Its volume comes from the music's, evenly for the ear.

With the C all 24 are as long as with the original, to the frame. Pictures that were rendered of both differ by at most 6 of 255 steps, and the sound by at most 3 of 32,768, with a shift of two samples. That was measured with a simpler rule for when a picture is due, which had the second and third logo's a blank early. With the rule above the three logos show the same picture at the same blank. The other films have not been measured again since, but for the intro and the length of the run `films`.

Later: begin at once instead of after four turns, show each picture for the moment at which it will be seen, and undo the change of colours if nobody wants it.

## Sound

- **A voice of the game's own is the chip's.** The sound library gave each sound the first free one of 64 voices, and so does the C, with the same loops and the same end.
- **Sounds that end are told when the game looks.** The driver's interrupt could come between a vertical blank and the moment a quarter of a frame later when the picture before is done, which is when the game goes on. The C tells both times.
- **The last piece of a spoken line is never heard on the console.** A line (`.STA`) is over for the library when its last piece begins, up to 0.19 seconds before its end. The C does the same for now.
- The start still reads the driver's file from the disc, although nobody needs it, so that the frames stay the same.

## What is left

1. The two differences above, `films` and `replays`, then the rest of the 106 runs with everything native. So far eight of them have been played that way.
2. Runs with memory units, by what is on the units in the end.
3. **A player with these libraries.** `tools/play.py` has to pass the list of waiting loops (`--waits`) and `KR_FRAME_CLOCK` on. Nobody has built one, so rewinding, playing online, Windows and macOS are untried. Such a player cannot be compared online with released ones, since the clock is another, so it must not connect to them (`KR_NET_MACHINE`).
4. The controller reader and the start-up code. After them nothing recompiled is called, and a build without generated code is possible: one that reads the program's data, and only that, from the player's own disc image.
5. Then what had to be like the original can go: the wait before films, drawing a frame later than need be, the sound driver's file at the start, the two blanks at the start, and the last piece of each spoken line.
