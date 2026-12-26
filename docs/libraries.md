# The libraries in C

On `main`, the [game’s own code](port.md) is in C and the libraries are still recompiled. The experimental `native` branch replaces those libraries. The [boundary page](library-boundary.md) has the survey. [Katana’s port tools](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/port.md#the-libraries) use `PORT` at a routine’s address and compare whole runs frame by frame.

The game calls [179 library routines](../symbols/swd_us_v1.001-library.csv), some through a pointer. **Since 23 December 2026 all of them are in C.** The console’s startup code at `0x8C010000` and the controller reader at `0x8C04D820` still use generated code in the comparison. The player substitutes [`native/swd_pad.c`](../native/swd_pad.c) for the latter. The [remaining work](#what-is-left) includes removing that build dependency.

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
python3 -B tools/swd_port.py runs BOOT DISC --work ../dc-work/native --define KR_FRAME_CLOCK --define KR_PATIENCE=KR_CPU_HZ --cases logos,films,replays,select
python3 -B tools/swd_port.py units BOOT DISC --work ../dc-work/native --define KR_FRAME_CLOCK --define KR_PATIENCE=KR_CPU_HZ
python3 -B tools/swd_port.py rewind BOOT DISC --work ../dc-work/native --define KR_FRAME_CLOCK --define KR_PATIENCE=KR_CPU_HZ --cases retry,logos
```

Both runs are on the clock by frames, one with everything recompiled and one with the C, and at every frame the whole main memory has to be the same but for what only the libraries know (`library_memory` in [`tools/swd_port.py`](../tools/swd_port.py)). Pictures are compared as well: what was sent for each, what holds for all of it, its palettes, and now and then all textures (`textures` in the script, [`KR_PICTURES`](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/headless.md#repeat-a-guest-time-checkpoint)).

On 23 December 2026:

- **With everything but pictures and the system:** `logos`, `films`, `select`, `desert`, `menu1`, `menu5`, `four0`, `battle1`, `replays`, `stakes1`, `hunt0`, `cooperative7`, `naboo`, `steer`, `options1`, `options2`, `quits` and `odds`, 105,245 frames, all the same.
- **With everything in the table:** `logos`, `select`, `desert`, `menu1`, `four0` and `battle1`, 32,157 frames and 30,111 pictures, all the same.
- At that point `films` differed from picture 583 on, and in `replays` frame 5,758 came a blank later in the recompiled game. Coda reproduced both on `e954a27` with Katana `32898f6`.

### The background

The slogan in [title.c](../port/title.c) asks for black at cycle 2,083,880,645 in `films`. The library accepts the corners at `0x8C0C51DC`. Bit `0x100` at `0x8C1B243C` is set. The game cannot open the next picture yet. Picture 581 starts drawing at 2,086,380,645 and the bit clears. The game gets a slot at 2,087,213,978. The grey lasts for the rest of the run.

The [replacement](../port/console_picture.c) keeps the requested corners separately. Submitting a picture at `0x8C0C1F28` commits the change for all pictures still waiting to draw. Starting a draw consumes an outstanding request even when the picture that asked for it has yet to be submitted.

Coda moved just the request in a temporary copy of `swd_show_slogan`. The checker uses that routine on both sides because `0x8C0614A0` is in `unset`. The reference side still calls the recompiled picture library. The first black picture agreed in all five trials. Each compared all 584 pictures up to cycle 2,600,000,000.

| When the corners were requested | First black picture after the slogan |
| --- | --- |
| As in the game | Still grey through 584 |
| Immediately after opening the picture | 582 |
| After draining the queue at `0x8C0C4E74` | 583 |
| After one extra blank at `0x8C0C6E30` | 582 |
| After two extra blanks | 583 |

### The clock

The two scan lines in the first pictures of `logos` come from the controller callbacks. The calls at `0x8C035EE8` and `0x8C036062` each read the scan line. Their return addresses are `0x8C035EEC` and `0x8C036066`. [console_pads.c](../port/console_pads.c) waits once at each. A callback newly registered during a pending blank starts with the next one. Starting one blank too early changes the game's seed at `0x8C0EBD20`. Fixing those two lines alone still left the replay discrepancy.

At frame 5,757 of `replays` both sides reached cycle 21,347,212,052. While freeing entries at `0x8C0CC7E8`, the recompiled library did over 110 million cycles' worth of finite work. At 100 million the fallback began charging for that work, adding a blank. Giving the comparison a one-second limit made frame 5,758 agree at 21,379,724,747. A second warning at `0x8C0C2120` led to a real wait. Its caller at `0x8C0C4E7A` polls until the picture queue is empty. That loop is now in the [wait list](../native/waits-us-v1.001.txt). The runtime's usual limit stays at half a second for other users.

With both changes on Linux GCC 15, `films` matched all 3,457 game states and 1,122 pictures. `replays` matched 7,833 and 6,745. In these two runs all picture times also matched. The frame observation times still differed by one scan line at 599 and 56 frames respectively. The comparison excludes those times as described above.

### Memory units

The replacement can complete a save sooner. The separate `units` command starts both runs with the same files in private directories and compares every filename and final byte. All 12 cases matched on Linux GCC 15. `units1` left two images and the others one each, totalling 1,703,936 bytes. These are final contents only. The 12 cases are `saves1`, `saves2`, `names1` through `names3`, `units1` through `units6` and `loses` in [port_runs.py](../tools/port_runs.py) and [port_menus.py](../tools/port_menus.py).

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

### Returning to a film

The loop in [movies.c](../port/movies.c) offers no manual save. A rollback can still interrupt it. In the Windows headless run `retry` with `KR_STATE_REWIND=9:8`, the first difference on replay was at safe point 41. The decoder had advanced while the game went back. There were 32,046 different bytes of sound memory starting at `0x1F8000` and 941 of video memory starting at `0x202800`. The Windows player's separate `--rollback-check 8` caught it at frame 60.

[console_films.c](../port/console_films.c) keeps the file's start sector and length with the number of pictures shown and the number of samples filled at `0x8C33A660`. These go back with memory. The film reader can play the requested picture and samples again at those positions. If the film has since closed, it can reopen it. No address inside a decoder goes into a checkpoint.

Windows Clang 20.1.8 reached all 780 safe points in `retry` and repeated 688 of them in 86 rewinds. A longer jump in `logos` (`KR_STATE_REWIND=31:30`) repeated 1,740 of 1,800 in 58 rewinds. The repeated fingerprints matched in both tests and `KR_STATE_VERIFY_PAGES=1` found no unmarked writes.

## Sound

- **A voice of the game's own is the chip's.** The sound library gave each sound the first free one of 64 voices, and so does the C, with the same loops and the same end.
- **Sounds that end are told when the game looks.** The driver's interrupt could come between a vertical blank and the moment a quarter of a frame later when the picture before is done, which is when the game goes on. The C tells both times.
- **The last piece of a spoken line is never heard on the console.** A line (`.STA`) is over for the library when its last piece begins, up to 0.19 seconds before its end. The C does the same for now.
- The start still reads the driver's file from the disc, although nobody needs it, so that the frames stay the same.

## Player

The [installer](../tools/swd_install.py) and [bundle builder](../tools/swd_bundle_play.py) pass the [wait list](../native/waits-us-v1.001.txt), frame clock and patience limit to Katana. The compiled clock, limit and set of loop addresses contribute to the identity checked at connection time. The frame clock also has its own `KR_NET_MACHINE`. Even a two-player connection must reject the other clock before negotiating the port.

On Windows with Clang 20.1.8 and a GeForce RTX 5070 Ti, the corrected player repeated 2,808 frames in 351 rewinds with `--rollback-check 8 --frames 360`. All 11 periodic comparisons matched. A separate 6,600-frame solo run drew all 5,839 render requests. Local connections between the main and frame-clock players were refused in both directions with the message `the host plays another build`. Neither guest reached a game frame.

## What is left

1. Run fresh comparisons at port revision `013a76bb`. Thirteen paired runs and the 12 memory-unit cases were checked before the decoder change. Use the new binary for all 94 cases without memory units, the separate 12 file comparisons, and the 94 rewind checks. Repeat the Windows two-, three- and four-player matches with both film rollback and capture fixes.
2. Check the player on macOS and between machines. Keep the experimental clock separate from releases.
3. Finish the controller reader and startup path for a build that needs only program data from the player’s own disc at run time.
4. Once the reference checks are complete, decide which delays to keep. Candidates include the wait before films, drawing a frame late, reading the sound driver at startup, the two initial blanks and cutting off the last piece of a spoken line.
