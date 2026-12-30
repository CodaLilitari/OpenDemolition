# Files

Files are the [second family](library-boundary.md#order) to be replaced, and the first to leave the baseline: the game's reads are answered natively from the track files, with no drive model underneath.

**Where it stands (14 December 2026).** Katana has a [native file library](https://github.com/CodaLilitari/katana-recomp/blob/main/runtime/lib/kr_files.c), and [`native/`](../native) here puts it at this game's addresses. It has been [checked call by call](#checked-call-by-call) against the game's own library over all 21 scripted cases: **436,461,846 calls compared, no difference**. [On its own](#on-its-own) all 21 cases pass the startup check on it, once the game's random seed is pinned and the scripts follow the game. It is not frame for frame the baseline's run, and the references have not been moved to it. [Instant reads](#instant-reads) are in as an experiment: all 21 pass with them too, and a level is reached about three seconds sooner.

The rest of this page is the map it was written from: what the game and the other libraries ask of the file library, as read from the US V1.001 executable and from logs of its calls. No SDK header or manual was used; the names in brackets are descriptions, not the library's own.

## How it was read

- **The call log.** Katana's [`KR_CALLS`](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/headless.md#logging-calls-to-chosen-functions) prints every call of chosen functions with its arguments and its result. In the `shell` case the 17 functions it was pointed at are called 5,885 times; all but 204 of those are the two polled status functions.
- **The code.** The library's functions were disassembled with `sh4scan.py --dis` and read. Keep such listings out of the repository: they are the game's code.

## Two layers

The game calls the library in two ways.

**Directly**, for anything that works on an open file. These are short functions at `0x8C029000`–`0x8C0297C8` that read and write a file's record:

| Address | Calls in `shell` | What it does | Evidence |
| --- | ---: | --- | --- |
| `0x8C029000` | 4 | [Prepare a directory buffer] for a number of entries: writes 0, the number, 0 at its start | Six instructions |
| `0x8C029024` | 6 | [Close.] Stops a transfer that is under way, then clears the file's open flag. **It leaves 76 in R0** (the offset of that flag), and the movie library's caller tests it | 28 instructions; follows every completed load; the returns in the log |
| `0x8C02905C` | 4 | [Size in bytes] into the word at R5; returns 1 | 13 instructions |
| `0x8C029076` | 3 | [Size in sectors] into the word at R5; returns 1 | 13 instructions |
| `0x8C0292B4` | 155 | [Ask for sectors.] R4 file, R5 count, R6 buffer (refused with −14 unless its address is a multiple of 32). Clamps the count to what is left of the file, hands the request to the drive layer, marks the file busy and returns the count. It does not wait | 116 instructions; the log shows the count coming back at once |
| `0x8C0295D4` | not logged | [State of a file:] 0 nothing asked yet, 1 finished, 2 reading, 4 a drive request; −10 if not open. **This is the function called 435 million times in the 21 runs**: the game and the libraries spin on it until a read finishes | 12 instructions |
| `0x8C0295EC` | not called here | [Bytes transferred by the last request]: 0 while it is under way | 11 instructions; `0x71000` after a read of 226 sectors |
| `0x8C029730` | not called here | [Error code of a file] | 12 instructions |
| `0x8C0297C8` | never | [Set a file's error function] and its argument; called with the argument and the error when a request fails | 28 instructions, and where the completion code calls it |
| `0x8C02914E` | 7 | [Read and wait]: the same request, tried again until the drive is free, then a wait for it. Returns 0 | 71 instructions |
| `0x8C0291DC` | inside the library | [Ask for sectors into any buffer]: the request without the alignment rule | 105 instructions |
| `0x8C0290AA` | 1 | [Seek:] R5 sectors from R6 = 0 the start, 1 the position, 2 the end; −16 for another origin, −17 outside the file | 38 instructions |
| `0x8C0290F6` | never | [Position,] in sectors | 11 instructions |
| `0x8C02910C` | never | [At the end?] into the word at R5 | 20 instructions |
| `0x8C029602` | inside the library | [Stop:] finish what is under way and leave the file idle; −13 if the request under way is another file's | 150 instructions |
| `0x8C028F20` | inside the library | [Wait for a file:] serve the drive until the file is finished (0), failed (its error) or was never busy (−32) | Called by read-and-wait and by stop |

`0x8C02900C` jumps to the directory-loading stub with no buffer, which loads into the current directory. Nothing calls it in these runs.

**Through stubs** at `0x8C029848`–`0x8C029A6C`, for everything else. Each stub jumps through a table of 28 function pointers at `0x8C042814`, which start-up publishes at `0x8C045198`:

| Stub | Behind it | Calls in `shell` | What it does | Evidence |
| --- | --- | ---: | --- | --- |
| `0x8C029848` | `0x8C02A11C` | 1 | [Start the file system:] R4 = 8 files, R5 work area, R6 = 1,024 directory entries, R7 their buffer. Reads the disc's root directory. The game reaches this stub through a jump at `0x8C02A116` | Arguments; two one-sector reads inside it |
| `0x8C0298AE` | `0x8C02A38A` | 3 | [Load a directory by name] (`"SHELL"`, `"MOVIES"`) into a directory buffer in R5; one sector read each time; returns 0 | Log |
| `0x8C0298DA` | `0x8C02A49A` | 2 | [Make a directory buffer the current directory:] copies its 44-byte entries; −12 if they do not all fit | 53 instructions |
| `0x8C029906` | `0x8C02A5BC` | 6 | [Open by name.] R5 is a directory buffer, or 0 for the current directory. Returns a file, or 0 with error −8 (not found) or −9 (no file free) | 60 instructions; `"RESOURCE.TBL"`, `"SOUNDS.SND"`, `"audio64.drv"`, `"LUCAS.SFD"` |
| `0x8C029962` | `0x8C02A6DE` | 10 | [The library's own file,] used for drive requests; always `0x8C31AF40` | Four instructions |
| `0x8C02998E` | `0x8C02A838` | 1 | [Register a callback] in the game (`0x8C0C0B80`) | Argument |
| `0x8C0299BC` | `0x8C02A770` | 2,855 | [Drive status,] or −1 | 20 instructions |
| `0x8C0299D4` | `0x8C02A7A8` | 2,826 | [Ask the drive what the disc's audio is doing] (the 14-byte request the [music checks](startup.md#cd-audio-and-selection) see); −13 if the library's file is busy | 72 instructions |
| `0x8C0299EC` | `0x8C02A878` | 3 | [Play audio tracks:] first, last, repeats | `12, 12, 0` |
| `0x8C029A1C` | `0x8C02AA7C` | 6 | [Pause the music.] The game uses it to stop what is playing before it starts another track | Sends the drive's pause command (`0x16`) |
| `0x8C029A34`, `0x8C029A56` | `0x8C02AB26`, `0x8C02ABE2` | 0 | [Pause and resume the music] (`0x16`, `0x17`) | Called once each, in the `pause` and `resume` cases |
| `0x8C02994C` | `0x8C02A6D6` | 1 | [The file whose request is outstanding,] or 0 | Four instructions; the sound library asks |
| `0x8C029978` | `0x8C02A6AA` | 0 | [Serve the drive:] report an outstanding request finished if it is | The wait loops call it through the table |
| `0x8C0298F0` | `0x8C02A502` | 0 | [Where a named file is:] frame address, bytes and flags into three words at R5 | 37 instructions |
| `0x8C029934` | `0x8C02A638` | 0 | [Open a run of sectors] with no name: R4 frame address, R5 sectors | 47 instructions |
| `0x8C02987A` | `0x8C02A328` | 0 | [Shut down:] take back the two registrations, close every file | 49 instructions |

Eight more table entries are reached by nothing in the executable that these runs or a search of its direct calls found. The native build sends them to a function that stops the run and says so.

## What a file is

An open file is a record of 84 bytes in the library's work area. In `shell` every file the game, the sound library and the movie player open gets the same one, `0x8C31AF94`: nothing has two files open at once.

| Offset | Meaning |
| ---: | --- |
| 0 | The library's state |
| 8 | First sector, as a frame address (sector + 150) |
| 12, 16 | Size in bytes, and in sectors of 2,048 bytes, rounded up |
| 20 | Position, in sectors |
| 24 | Sectors transferred by the last request |
| 28, 60 | Sectors asked for, and the drive request's number |
| 52, 56 | Completion callback and its argument |
| 76 | Open flag |
| 80, 82 | State (0 when just opened), and error |

Further fields the reading added: offset 4 holds the number of the directory entry the file was opened from; 36 and 40 a function called when a read finishes, and its argument (nothing sets them in these runs); 52 and 56 the error function; 72 the kind of request outstanding (1 a read, 6 a drive command, 10 a poll of the music); 74 goes 1 and then 2 over a read. State 5 is a failed request.

**The drive's own record** (`0x8C31AF40`, the first of the nine) is also what the library reads the volume and directories through, a sector at a time, and it is left showing the last of those reads: after start-up it reads as a finished one-sector file at the root directory. The check below found that; the reading had not.

A directory buffer starts with the number of entries it holds, the number it has room for and the frame address of the directory that is in it (a buffer that already holds the directory asked for is not read again), and continues at offset 16 with entries of 44 bytes: first sector, size in bytes, the ISO 9660 flags byte, a hash of the name, then the name. A file's name is stored without its `;1`; the directory itself and its parent are stored as `.` and `..`. Names match in either case. The hash is the low byte of (218 + the sum of the name's characters, in capitals) / 4, and only entries whose hash matches are compared.

## What a load looks like

From the log, the game loading `SHELL/RESOURCE.TBL` (cycles; a frame is 3,333,333):

| Cycle | Call | Result |
| ---: | --- | --- |
| 109,738,699 | Prepare a directory buffer for 128 entries | |
| 109,738,723 | Load directory `"SHELL"` into it | 0, after one sector |
| 109,745,897 | Open `"RESOURCE.TBL"` in it | The file |
| 109,747,281 | Size in sectors, size in bytes | 1, 1 |
| 113,071,108 | Ask for 327 sectors | 327 |
| 116,400,461 | Close | |

Open, request and close are one frame apart each. **The game's loader takes a step per frame, and a read is not seen as finished until the library's own housekeeping has run**, though the baseline's drive has delivered the sectors at once.

That housekeeping is `0x8C029DD4`. The system library calls it once per frame, from `0x8C02E0E4`, with the work area the file system was started with: 777 times in the 780 frames of the `retry` case, 3,333,333 cycles apart. The request above went in at cycle 113,071,108, the next of those calls came at about 116,384,600, and the game saw the read finished and closed the file at 116,400,461. Reads that the library waits for itself (a directory sector, the sound driver) do not wait for the frame: its wait loop at `0x8C028F20` runs the drive layer's server on every turn and comes back within about 1,700 cycles.

So a native library keeps the baseline's timing if a request stays "reading" until the next call of `0x8C029DD4`, and that call is the natural place to hang the native housekeeping.

**Only one request can be outstanding**, a file's or the drive's own. While one is, a read returns 0 and reads nothing, and a request to the drive (play, pause, a poll of the music) returns −13. The game polls the music on almost every frame, and that poll stays outstanding until the next frame's housekeeping, so a few polls in every hundred are turned away (16 of 400 in `shell`).

## The native library

[`kr_files.c`](https://github.com/CodaLilitari/katana-recomp/blob/main/runtime/lib/kr_files.c) in Katana replaces the functions above: directories from the disc's ISO 9660 volume into the game's own buffers in the library's format, files as the same 84-byte records in the same place, reads straight from the track files, and the music through the mixer's disc input. It sends no drive commands and takes no virtual time. A request is carried out when it is made and reported finished at the next housekeeping call, as the library behaved over the baseline's drive.

Two files here make it this game's:

- [`native/files-us-v1.001.csv`](../native/files-us-v1.001.csv) puts 35 of its functions at this executable's addresses (`recompile.py --overrides`), and sends the eight unreached table entries to a function that stops the run.
- [`native/swd_files.c`](../native/swd_files.c) does what is the game's own: start-up registers the housekeeping with the system library (`0x8C02DEF8`, event `0x900`, priority 80) and the drive's interrupt (event `0xA40`), as the library did, and shut-down takes them back.

```sh
python3 -B katana-recomp/tools/headless.py PATH/1ST_READ.BIN --scratch ../builds --build-only \
    --overrides native/files-us-v1.001.csv --native native/swd_files.c
```

`KR_LOG_FILES=1` prints what is opened, read and played; `check_startup.py` reads those lines as it reads the baseline's drive log.

## Checked call by call

The first plan was to run the 21 cases on the native library and require the same summaries. That cannot work as a test of the library: its own code takes time, the replacement takes none, and [the game is sensitive to that](#on-its-own) in three ways. So the check is made the other way round.

[`native/files-check-us-v1.001.csv`](../native/files-check-us-v1.001.csv) and [`native/swd_files_check.c`](../native/swd_files_check.c) build a runner in which the game still runs on its own file library, and **every call of a replaced function is also given to the replacement, in a second copy of main memory, and the two are compared**: the result in R0, all nine file records field by field, and whatever that function writes (a directory buffer entry by entry, the sectors read, the 14 bytes a poll of the music returns). The game carries on from the original's answers, so the run is cycle for cycle the baseline's and nothing is disturbed by the checking. The library's calls to itself are let through unchecked; they are told by where they return to. Katana's [`kr_files_check`](https://github.com/CodaLilitari/katana-recomp/blob/main/runtime/include/kr/kr_files.h) does the comparing.

```sh
python3 -B katana-recomp/tools/headless.py PATH/1ST_READ.BIN --scratch ../builds --build-only \
    --overrides native/files-check-us-v1.001.csv --native native/swd_files_check.c
```

Run a case with that runner as usual; it ends with `files check: N calls compared, M differences`, after a line for each of the first 40 differences.

**Result at Katana 1f8f4fe: all 21 cases, 436,461,846 calls compared, 0 differences.** Each case reached its cycle target on the same cycle as the baseline. Linux, GCC 13.3 only.

What it found on the way, each a thing the reading had missed:

- **The drive's own record** is used for the library's internal reads and shows the last of them (above).
- **What is left in R0** by functions that return nothing is sometimes used: closing a file leaves 76 there and a caller tests it. The replacements leave what the library left.
- **The housekeeping returns 1**, with or without anything to finish.

**That the check bites** was tried with deliberate faults in the replacement, one at a time, on the `retry` case: a wrong byte count after a read (2,547 differences), a wrong name hash (104), a wrong byte in the music poll (476), a wrong drive status (745), names cut short (2,174,933), 0 in R0 after a close (5), housekeeping that finishes nothing (1,882,306), the drive's record left idle after an internal read (99,071). All eight were reported.

**What it cannot show**, because the game never does it in these cases:

- **A read asked for while another request is outstanding.** The rule (it returns 0 and reads nothing) is from the code alone: removing it from the replacement changes nothing in `desert`. The same goes for read-and-wait arriving while the drive is busy.
- **Failures.** No read fails and no file is missing in these runs. The replacement's error value for a failed read (−1) is its own; the library's depends on what the drive reports.
- **The functions nothing calls**: position, at-end, error, the file error function, where-is-a-file, open-a-run, serve, shut-down, and loading a directory by a path from the root. They are written from the code and tested in Katana against a disc image of its own, not against the game.
- Two fields of a record are not kept: the request number at 60 (compared only as zero or not) and the transfer-mode word at 78.

## On its own

With the native library in place of the game's, every case starts, loads and reaches its cycle target. At first only three of the 21 passed the startup check. Two causes were found, neither a fault in the library, and both are now handled:

- **The game seeds its random numbers from the console's timer at start-up.** `0x8C04E7EA` calls the C library's seeding function (`0x8C0CD4BC`) with a timer count on frame 2. The native library starts up 21,715 cycles sooner, the seed was `0x51E5` where the baseline's is `0x523A`, and everything drawn from it differed: `select` opened `WVSH003.STA` where the baseline opens `WVSH004.STA` (the line is picked with two bits of a random number), with every screen reached on the same frame. [`native/swd_seed.c`](../native/swd_seed.c) stands at the seeding function and takes the seed from `SWD_SEED` when that is set.
- **The scripts pressed buttons on fixed frames.** [`check_startup.py --follow`](startup.md#scripts-that-follow-the-game) counts each press from the frame the game enters the screen it is meant for.

```sh
python3 -B katana-recomp/tools/headless.py PATH/1ST_READ.BIN --scratch ../builds --build-only \
    --overrides native/files-us-v1.001.csv --overrides native/seed-us-v1.001.csv \
    --native native/swd_files.c --native native/swd_seed.c
python3 -B tools/check_startup.py PATH_TO_THAT_RUNNER PATH/1ST_READ.BIN PATH/tracks --suite all --follow
```

**With both, all 21 cases pass the startup check on the native library**: the same screens, the same files and voice lines, the same music, the same arenas loaded, the level loop entered, paused and resumed. In `steer`, the case looked at closely, the five screens up to the vehicle choice are entered on the baseline's own frames (105, 405, 804, 1,873 and 2,348), the first object pass of the level one frame later than on the baseline (3,561), and the level loop five frames sooner (3,854): the game answers the press that starts the level in three frames where on the baseline it took nine.

It is still not the baseline's run to the last number, and cannot be:

| Cases | What differs from the baseline's summary |
| --- | --- |
| `logos` | Nothing |
| `retry`, `shell`, `select`, `select1` | A sound-library function the movie player calls runs 70 times, not 68: the movie stops a frame later after the skip. In `retry` the cause was followed to the movie player reading 64 sectors on frame 63 where the baseline read 32, because its decoder had had more time |
| `right2450` | The same, and one sound interrupt fewer |
| The other 15 (a level is played) | The level loop begins up to 5 frames sooner or later, so everything counted over the run differs a little: 798 frames of play in `steer` against 793 |

And once a level is running the game itself is not the same to the last digit. In `steer` the car's position agrees with the baseline's for the first nine samples and then differs in the sixth significant figure (951.0272 against 951.0246). **The game measures each frame with the timer** (its code calls the timer-difference function `0x8C02D0A8` 47,510 times in the level cases), and a library that takes no time changes what it measures. That is not the file library's to fix; it belongs to the timing family, and it is the same thing online play will need: frames whose length the runtime decides.

(In every case the count of DMA reads is lower than the baseline's, which is not a difference in behaviour: the baseline's count includes the library's own reads of the volume and directories.)

So the references are not moved. What stands for the native library is the call-by-call check and these 21 passes. The build does repeat itself: all 21 cases run a second time gave the same summaries.

## Instant reads

**In the port** a player has this since 30 December: [`console_disc.c`](../port/console_disc.c) switches on Katana's instant reads as part of the [shorter loading](play.md#faster-than-the-console), and the bar that says how far an arena is waits less ([`loading.c`](../port/loading.c)). The rest of this section is about the experiment of 15 December, in the recompiled game.

`SWD_INSTANT_FILES=1` (read by [`native/swd_files.c`](../native/swd_files.c) at start-up) switches on Katana's instant reads: a read is finished when it is asked for. It is an experiment, off by default.

**What it does to the game.** In `select` the five screens up to the vehicle choice are reached on frames 103, 401, 762, 1,832 and 2,308, against 105, 405, 804, 1,873 and 2,348: about 40 frames sooner by the third screen. Most of a load is the game's own steps, one a frame, so this is not yet "instant loading".

**Two things it showed.**

- **The music's requests must keep their frame.** With play, pause and the music poll finished at once as well, the game never paused or restarted a track: it started track 12, then track 4, and nothing else. Its music code depends on a request taking until the next frame. So only reads are instant, and the drive's own requests are left as the library timed them; with that the shell's music is as on the baseline.
- **The game draws a random number every frame in the shell**, so how long its screens take decides what it draws later: which of the four voice lines a selection plays, and which other vehicles are in the arena (the mask of bundles it loads from `COMMON.EXP`). On the baseline's timing those come out as the references have them. On another timing they are another, equally valid, draw.

So a following run now takes those two from the game and holds everything else to them: `--follow` accepts whichever one line of the right vehicle was read, in full, and no other, and reads the bundle mask from the game's own call (`0x8C079720`), held to the same number of bundles, with every one of them read and loaded as before. On the baseline and on the native library without instant reads the draws are the baseline's, and nothing changes.

**Result: all 21 cases pass with instant reads**, run as one suite so that the three position cases are compared with each other. At first 18 did. `frames`, `drive` and `steer` sample the car's position, which was already read through the car's own object (the game passes it in R4), but the check also required that object to be where it is on the baseline, and with other vehicles in the arena it is somewhere else. A following run now requires only that it stays in one place in main memory, and takes the frames the input was held over from the run itself.

| `steer` | Samples of the car in the run | Where it ends (x, y, z) | First sample that answers the input |
| --- | ---: | --- | ---: |
| Baseline | 792 | 960.47, 40.97, 985.59 | 152 |
| Native file library | 797 | 961.30, 41.00, 986.99 | 149 |
| With instant reads | 987 | 961.30, 41.02, 990.04 | 149 |

The runs all stop on the same cycle, so the third column of samples is the measure of what instant reads buy: **the level is reached about 190 frames sooner**, a little over three seconds.

## The plan

1. ~~A native file library in Katana, keyed to this game's addresses by an overrides file here.~~ Done.
2. ~~Proof that it gives the same answers.~~ Done by the call-by-call check, not by matching summaries.
3. ~~Cases that follow the game and not the clock, and a seed that can be set.~~ Done; all 21 pass on the native library.
4. ~~Instant reads.~~ In as an option; all 21 cases pass with it.
5. **References of its own for the native-library build**, pinned once: it repeats itself exactly, as the baseline does. And a decision on whether instant reads become the default.
6. ~~The play build on the native library.~~ [It builds and runs](play.md#build-and-run); nobody has played it yet.
7. Loose files in place of files on the disc.

What is not known yet: what the registered callback at `0x8C0C0B80` does when a read fails; how errors reach the game; the option structure at `[0x8C37A63C]` that shifts track numbers and treats the root directory specially when its first word is 1. The replacement ignores it, and the check shows no difference from that in these runs.
