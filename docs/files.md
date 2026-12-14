# Files

Files are the [second family](library-boundary.md#order) to be replaced, and the first to leave the baseline: the game's reads are answered natively from the track files, with no drive model underneath.

**Where it stands (14 December 2026).** Katana has a [native file library](https://github.com/CodaLilitari/katana-recomp/blob/main/runtime/lib/kr_files.c), and [`native/`](../native) here puts it at this game's addresses. It has been [checked call by call](#checked-call-by-call) against the game's own library over all 21 scripted cases: **436,461,846 calls compared, no difference**. [On its own](#on-its-own) the game starts, loads and plays on it in every case, but not frame for frame as on the baseline, and the references have not been moved to it. Loading is not instant yet.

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

The first plan was to run the 21 cases on the native library and require the same summaries. That cannot work as a test of the library: its own code takes time, the replacement takes none, and [the game is sensitive to that](#on-its-own). So the check is made the other way round.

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

With the native library in place of the game's (the first build above), every case starts, loads and reaches its cycle target. Three were compared with the baseline's summaries before the comparison lost its footing:

| Case | What differs from the baseline |
| --- | --- |
| `logos` | 84 more geometry blocks and 42 more vertices over the run |
| `retry` | A sound-library function is called 70 times, not 68 |
| `shell` | 28 fewer sprites and 740 fewer geometry blocks over the run |

(The count of DMA reads is 6 lower in each, which is not a difference in behaviour: the baseline's count includes the library's own reads of the volume and directories.)

Those are a frame's worth of difference here and there, and the cause was traced in `retry`. The movie player asks for more data according to how far its decoder has got, the decoder runs in the time the main loop has left, and the main loop has more time left when the file library's functions cost nothing: at frame 63 it read 64 sectors where the baseline read 32, and after the skip the movie library was still being run on frame 97, a frame longer than on the baseline.

**The other 18 cases then take a different path.** Their scripts press buttons on fixed frames, and the game picks the selection voice line by where its random numbers stand when the confirm button lands: on the native library `select` opens `WVSH003.STA` where the baseline opens `WVSH004.STA`, with every other file opened in the same order. The checks rightly fail. Nothing in this says the library answers wrongly (the call-by-call check covers that); it says that **the scripted cases depend on the baseline's timing to the frame**, and anything that changes timing, as instant loading is meant to, will move them.

## The plan

1. ~~A native file library in Katana, keyed to this game's addresses by an overrides file here.~~ Done.
2. ~~Proof that it gives the same answers.~~ Done by the call-by-call check, not by matching summaries.
3. **Make the cases follow the game and not the clock.** A script that presses "confirm" a number of frames after a screen appears, in place of on frame 2,875, stays valid when loading gets faster. Until that exists there is no reference to hold a native-library build against. This is the next piece of work, and it will be needed again for every library replaced after this one.
4. **Then run on the native library, and make reads instant.** A read completes when it is asked for. The references move once, deliberately.

What is not known yet: what the registered callback at `0x8C0C0B80` does when a read fails; how errors reach the game; the option structure at `[0x8C37A63C]` that shifts track numbers and treats the root directory specially when its first word is 1. The replacement ignores it, and the check shows no difference from that in these runs.
