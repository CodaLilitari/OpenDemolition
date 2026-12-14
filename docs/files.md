# Files

Files are the [second family](library-boundary.md#order) to be replaced, and the first to leave the baseline: the game's reads will be answered natively from the track files, with no drive model underneath. **As of 14 December 2026 nothing is replaced yet.** This page is the map that the replacement will be written from: what the game and the other libraries ask of the file library, as read from the US V1.001 executable and from a log of its calls. No SDK header or manual was used; the names in brackets are descriptions, not the library's own.

## How it was read

- **The call log.** Katana's [`KR_CALLS`](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/headless.md#logging-calls-to-chosen-functions) prints every call of chosen functions with its arguments and its result. In the `shell` case the 17 functions it was pointed at are called 5,885 times; all but 204 of those are the two polled status functions.
- **The code.** The library's functions were disassembled with `sh4scan.py --dis` and read. Keep such listings out of the repository: they are the game's code.

## Two layers

The game calls the library in two ways.

**Directly**, for anything that works on an open file. These are short functions at `0x8C029000`–`0x8C0297C8` that read and write a file's record:

| Address | Calls in `shell` | What it does | Evidence |
| --- | ---: | --- | --- |
| `0x8C029000` | 4 | [Prepare a directory buffer] for a number of entries: writes 0, the number, 0 at its start | Six instructions |
| `0x8C029024` | 6 | [Close.] Stops a transfer that is under way, then clears the file's open flag | 28 instructions; follows every completed load |
| `0x8C02905C` | 4 | [Size in bytes] into the word at R5; returns 1 | 13 instructions |
| `0x8C029076` | 3 | [Size in sectors] into the word at R5; returns 1 | 13 instructions |
| `0x8C0292B4` | 155 | [Ask for sectors.] R4 file, R5 count, R6 buffer (refused with −14 unless its address is a multiple of 32). Clamps the count to what is left of the file, hands the request to the drive layer, marks the file busy and returns the count. It does not wait | 116 instructions; the log shows the count coming back at once |
| `0x8C0295D4` | not logged | [State of a file:] 0 nothing asked yet, 1 finished, 2 reading, 4 a drive request; −10 if not open. **This is the function called 435 million times in the 21 runs**: the game and the libraries spin on it until a read finishes | 12 instructions |
| `0x8C0295EC` | not called here | [Sectors transferred so far] | 11 instructions |
| `0x8C029730` | not called here | [Error code of a file] | 12 instructions |
| `0x8C0297C8` | not called here | [Set a file's completion callback] and its argument | 28 instructions |
| `0x8C02914E` | inside the library | [Read and wait]: the same request, then a wait for it | Calls the request and a wait loop |

`0x8C0290AA`, `0x8C0290F6`, `0x8C02910C`, `0x8C02900C` and `0x8C029602` are called by the movie and stream libraries and have not been read yet (by position and callers: seek, tell and stop).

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
| `0x8C029A1C` | `0x8C02AA7C` | 6 | In the music code after each status request; not read yet | |
| `0x8C029A34`, `0x8C029A56` | `0x8C02AB26`, `0x8C02ABE2` | 0 | [Pause and resume the music] | Called once each, in the `pause` and `resume` cases |

Ten more table entries have stubs that these runs never call.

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

A directory buffer starts with the number of entries it holds, the number it has room for and one more word, and continues at offset 16 with entries of 44 bytes: first sector, size in bytes, then the name.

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

## The plan

1. **A native file library** in Katana (`runtime/lib`), keyed to this game's addresses by an overrides file here: ISO 9660 directories and sector reads straight from the track files, the audio-track calls routed to the mixer's disc input, no drive commands.
2. **First with the baseline's timing.** A read completes at the same moment the game would have seen it complete, so the 21 cases, the frames and the sound digests must come out the same. That is the proof that the replacement asks for the same files and gives the same answers.
3. **Then instantly.** A read completes when it is asked for. The scripted cases press buttons on fixed frames, so they will reach things sooner and their references will move; that is a deliberate change, made once.

What is not known yet: the five unread functions above; what the registered callback at `0x8C0C0B80` is called for; how errors (a missing file, a read past the end) reach the game; and whether anything reads a file's record directly instead of through these functions.
