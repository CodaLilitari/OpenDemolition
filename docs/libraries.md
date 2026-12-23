# The libraries in C

The game's own code is [all in C](port.md). What is still recompiled are the libraries that it was linked with, and this page is about replacing those. That happens on the branch `native`. The [boundary page](library-boundary.md) has the survey that came before, and [Katana's page about ports](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/port.md#the-libraries) says how it works: `PORT` at a routine's address, C that does what the routine was for, and whole runs compared frame by frame on a clock that goes by frames.

The game calls 193 routines of its libraries ([the list](../symbols/swd_us_v1.001-library.csv)), some through a pointer. 134 are in C.

| File | Stands for | Works with |
| --- | --- | --- |
| [`library.c`](../port/library.c), [`texts.c`](../port/texts.c), [`memory.c`](../port/memory.c) | The C library, the compiler's own routines and the heap. Compared call by call | Nothing |
| [`console_disc.c`](../port/console_disc.c) | Files on the disc and the drive | `kr_files.h` |
| [`console_units.c`](../port/console_units.c) | Memory units | `kr_backup.h` |
| [`console_pads.c`](../port/console_pads.c) | Controllers | `kr_maple.h` |
| [`console_sound.c`](../port/console_sound.c) | Sounds, streams, and the driver on the sound chip | `kr_voice.h` |
| [`console_films.c`](../port/console_films.c) | CRI's Sofdec: films | `kr_film.h`, `kr_voice.h` |
| [`console.c`](../port/console.c) | The console's system: so far it only hands events on to the original | |
| Missing | Kamui2: textures, lists and pictures, 31 routines. The system: interrupts, timers, clock, settings and how memory units are begun and ended, 27 | |

At first each does exactly what the library did, down to the frame in which something ends. That is how one knows that it is right. What the library did only for its own sake is marked in the code, to be dropped once everything is native.

## How it is compared

```sh
python3 -B tools/swd_port.py runs BOOT DISC --work ../dc-work/native --define KR_FRAME_CLOCK --cases logos,films,desert,battle1
```

Both runs are on the clock by frames, one with everything recompiled and one with the C, and at every frame the whole main memory has to be the same but for what only the libraries know (`library_memory` in [`tools/swd_port.py`](../tools/swd_port.py)). On 23 December 2026, with everything in the table: `logos`, `films`, `select`, `desert`, `menu1`, `menu5`, `four0`, `battle1`, `replays`, `stakes1`, `hunt0`, `cooperative7`, `naboo`, `steer`, `options1`, `options2`, `quits` and `odds`, 105,245 frames, all the same.

Runs with memory units differ by design, since a unit is written at once: of those only what is on the units in the end can be compared, which the tool cannot do by itself yet.

## Films

Demolition has 24 films: three logos, the intro, and an ending for each driver who loses or wins. They are MPEG-1 with ADX sound, 320 pixels wide and 480, 240 or 208 high.

The game's own loop for a film ([`movies.c`](../port/movies.c)) asks the library for each picture that it draws, and at every step the library does a little. What the original does when, measured in the runs `logos` and `films` and with twenty other films put in the logos' place:

- The library needs four turns of the loop before it shows anything. In the fifth the first picture is drawn and the sound begins. Before that it keeps the CPU from the game twice, until the second blank in the first turn and until the next one in the second.
- From then on picture number *blanks × pictures a second ÷ 60* is due. It goes into the one of two textures that was not drawn last.
- The film is over at the first blank at which all pictures have had their time and more samples have been heard than there are, rounded down to sixteen. The game hears of it one picture later. This fits all 24 films, including four that would be a picture shorter with "as many" in place of "more".
- A film of half the screen's size is shown twice as large, without the outermost half pixel, and any other fills the screen. The texture is made a little darker (`E0E0E0`) and black a little lighter (`060606`).
- Its volume comes from the music's, evenly for the ear.

With the C all 24 are as long as with the original, to the frame. Pictures that were rendered of both differ by at most 6 of 255 steps, and the sound by at most 3 of 32,768, with a shift of two samples. In the second and third logo the C's pictures are on the screen a blank earlier, because the original had one more waiting to be drawn; that brings them nearer to their sound.

Later: begin at once instead of after four turns, show each picture for the moment at which it will be seen, and undo the change of colours if nobody wants it.

## Sound

- **A voice of the game's own is the chip's.** The sound library gave each sound the first free one of 64 voices, and so does the C, with the same loops and the same end.
- **Sounds that end are told when the game looks.** The driver's interrupt could come between a vertical blank and the moment a quarter of a frame later when the picture before is done, which is when the game goes on. The C tells both times.
- **The last piece of a spoken line is never heard on the console.** A line (`.STA`) is over for the library when its last piece begins, up to 0.19 seconds before its end. The C does the same for now.
- The start still reads the driver's file from the disc, although nobody needs it, so that the frames stay the same.
