# Saves

Demolition saves to a memory unit (VMU). On 15 December 2026 Andrei chose to do saves the way sound was done, on the baseline first. Katana's controller model has a [memory unit](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/maple.md#memory-units), kept as a file on disk, under the game's own save library. The game creates its save there and loads it at the next start. The same day [Katana's native save library](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/backup.md) followed, with [this game's table and glue](#the-native-library): with it the game makes the same unit, byte for byte, and nothing about storage goes over the bus.

## Saving now

The current [native player](native.md#saves-and-online-play) uses C to read and write the existing VMU format. Its F5/F9 quick save is `states/quick-native.state`. Keep earlier `quick.state` files with the player that made them. They do not replace your VMU saves.

- **Using [one-time setup](play.md#one-time-setup)** automatically enables an offline memory unit at `saves/A1.bin` inside the [selected player folder](play.md#reopen-setup). Choose **Yes** at the first prompt to create the save. Close the game before backing up or moving VMU files.
- **Manual builds** use `--memory FOLDER` to keep the units in a chosen folder. `A1.bin` is the one in port A's first socket. Without the option a manual build finds no unit.
- **Headless:** `KR_MAPLE_MEMORY=FOLDER`, the same folder rules.
- **Either library.** A build made with `--overrides native/backup-us-v1.001.csv --native native/swd_backup.c` saves through the native library; without them, through the game's own. The units are the same files.
- **The first start with a new unit** reads it and asks: "No Star Wars Demolition game detected on VMU in Port A Expansion Socket 1. Do you want to create one now (if you do not create one, saving will be disabled)?" Yes, to the left of No, creates the save. No turns saving off for that session.
- **The next start** reads the save and says "Star Wars Demolition game loaded successfully."
- **With no unit** the game says "No VMU detected or none selected", as in every [reference case](startup.md). Those cases run without a unit and still match.

## What the game writes

| | |
| --- | --- |
| File | `SWDEMOLI.TIO` (string at `0x8C0DB718`), a data file of 6 blocks: 199 down to 194, as a Visual Memory fills from the top |
| Directory and FAT | its entry in block 253; the FAT in block 254 |
| Header | "SW Demolition" for the unit's own screen (`0x8C0DB740`), "Star Wars Demolition" for the console's file manager (`0x8C0DB728`), three icons |
| Time stamp | the virtual clock's: 1 January 2000, 00:00:09 |
| Then | it reads the six blocks back |

Every block goes out in four writes of 128 bytes and is stored by the Get Last Error after them. On the second start the game reads the root block, the FAT, the directory and the six blocks, and writes nothing.

Run the checker from the directory where your relative paths make sense. It resolves the local runner, boot file and tracks before starting each child in a fresh temporary directory. A bare runner name can also come from `PATH`. Quote paths containing spaces. See the [path regression test](../tests/test_saves.py).

`tools/check_saves.py RUNNER BOOT TRACKS` runs both starts on a fresh unit with a trace build, checks the file system the game wrote and that loading leaves it unchanged, and compares the unit with [`data/saves-us-v1.001.json`](../data/saves-us-v1.001.json): a digest of the whole image and one of the file's six blocks. The play build makes the same unit from the same choices, byte for byte, on Linux and on Windows: on 15 December the ninth Windows build ran the same two starts from a script on Andrei's PC (NVIDIA RTX 5070 Ti), with the offer and the "loaded" message on screen at render request 68 each time, and left a unit with the pinned digest. The second start only read. Nothing from the unit is committed. `tests/test_saves.py` checks the reading of the file system and of the logs without a disc.

## Saving after a match

The [native player](native.md#verification) completed a three-minute Droid Hunt, returned to the menus and wrote the six blocks of `SWDEMOLI.TIO`. A fresh process loaded the changed hunt count and left the card untouched. The test used controller input only. Starting with empty test directories on Windows x64 and Linux x86-64, the headless runs produced identical 131,072-byte cards.

The [results code](../port/results.c) increments the hunt count. On return to the menu, [the game](../port/menus.c) calls [`swd_keep_progress`](../port/progress.c). The first prompt after a restart lets us read the three words at `0x8C214260` covering [wins, losses, droids, hunts and money](../port/match.h) for profile zero.

The two [controller timings](../native/swd_pad.c) give different scores for the same script. In both cases the hunt count went from zero to one.

| Timing in the match | Droids | Words after reload | SHA-256 of `A1.bin` |
| --- | ---: | --- | --- |
| Headless default, original reader | 0 | `00000000,00010000,00000000` | `e1fecf5b228d0030f980882fb898ebb81f7a7462eaea294e461a04b24075e0fc` |
| Windows player default, newest reading | 1 | `00000000,00010001,00000000` | `a8ff54b6e37deb686bc3bf02feb3a7cf3db7cb9b317f054ef857e34be276b454` |

With the same test card and only `SWD_FRESH_INPUT=1` added for the match, the Windows headless runner reproduced the playable build's entire card. A separate process loaded that card with the original reader and recovered the same counters.

To repeat this with the [headless runner](native.md#check-the-native-game-with-your-own-disc), use a disposable `KR_MAPLE_MEMORY` directory. Start with the card from `saves1` and then `names3` in [`port_runs.cases()`](../tools/port_runs.py). Keep the same folder between processes. Use the following controller script for 18,600 frames. The 290-frame shift allows for the profile row on the main menu. To verify the reload, start again for 720 frames with [`port_menus.TITLE`](../tools/port_menus.py), `KR_WATCH=8c05fec0` and `KR_WATCH_VEC=8c05fec0:8c214260`. Use `KR_LOG_BACKUP=1` to see the file operations.

```python
# Run with the project's tools directory on the Python import path.
import port_menus as menu
import port_runs as game

changes = game.one_player(3, arena=1, craft=2, seed=700, last=15400).split(",")
inputs = [item.split(":", 1) for item in changes]
shifted = [f"{int(frame) + 290}:{buttons}" for frame, buttons in inputs if int(frame) >= 1000]
script = menu.with_unit(menu.walk(1240, (0, game.DOWN)), shifted,
                        game.presses((16290, game.Y), (16690, game.Y)))
```

## The native library

[`native/backup-us-v1.001.csv`](../native/backup-us-v1.001.csv) puts the native functions at thirteen addresses: the twelve the game calls and the service the library had the system call each frame (`0x8C02F30C`). [`native/swd_backup.c`](../native/swd_backup.c) does starting and stopping, which are the game's own. Start-up (`0x8C02F1B4`) registers the service in the library's slot with the system's `0x8C0368CA` (the slot's number is at `0x8C0430A0`), calls the manager's function, and returns 0 as the library always did. Stopping (`0x8C02F29A`) returns −1 while an operation is outstanding, which the game asks again on, and otherwise takes the slot back.

```sh
python3 -B katana-recomp/tools/headless.py PATH/1ST_READ.BIN --scratch ../builds --build-only \
    --overrides native/backup-us-v1.001.csv --native native/swd_backup.c
python3 -B tools/check_saves.py --native PATH_TO_RUNNER PATH/1ST_READ.BIN ../dc-work/tracks
```

Checked on 15 December 2026 on Linux (GCC 13.3, Katana's native library as first committed):

- **The save check.** On a build with this table alone, and on one with every native table (files, seed, pad and saves), the game sized and mounted the unit, saved its six blocks, and at the next start loaded them, with no storage request on the bus. Both units were the baseline's, byte for byte (digest `0e235784…`), date and all.
- **The 21 reference cases, with no unit,** reach the same places with the same music, levels, resources and driving, but not number for number. The library's start-up took 126,345 cycles and its service 183 a frame; the replacement takes none. In 20 cases a function the intro movies poll (`0x8C0D0CE6`) is called twice more, with 3,600 more store-queue writes; in four, what is drawn differs a little, and in three of those a few frames more or fewer are drawn by the end (−2, −6, +1). The same calls into the manager are made in the same order. Charging the same cycles back at the same two places did not make them match either, so the unit is the comparison that holds.

## Who does what

- **The front end's state machine** (`0x8C06A7C0`) clears an eight-slot table (`0x8C05F580` per slot: 36 bytes each at `0x8C214248`). It opens a message box with `0x8C05FEC0`, which returns the choice: "No VMU detected" from `0x8C06AC5A`, the offer to create a save from `0x8C06ADDA` (text `0x8C0DCE70`, formatted with the port and socket), "loaded successfully" from `0x8C06ABD0` (text `0x8C0DCC34`).
- **The save routine** (`0x8C0610A0`) builds the file with both descriptions. `0x8C061020` looks for `SWDEMOLI.TIO` in a slot's file list: up to 200 entries of 26 bytes, the count at `0x8C20490C + 4 × slot`, the list's address at `0x8C0EC9D0 + 4 × slot`, compared with `strcmp` (`0x8C0CD504`).
- **The game's memory-unit manager**, 48 functions from `0x8C0B8200` to `0x8C0B9620`, keeps a 92-byte record per drive at `0x8C21CC94 + 92 × drive`. Its handler `0x8C0B91A0(drive, operation, result)` is the library's callback. When operation 18 finishes, the result is how many blocks of work space the drive needs; the manager allocates that many times 512, plus 32, and mounts the drive with `0x8C02FDC4(drive, buffer, size)` (`0x8C0B8B40`). Operation 1 finishing means the mount is done. The string "SAVEFILE" (`0x8C0DF080`) is used here too (`0x8C0B90A0`).
- **The save library** sits at the end of the Shinobi block: `0x8C02F1B4` to `0x8C02FDC4`, with `0x8C02ADD8`, `0x8C02AE88`, `0x8C02AF3C`, `0x8C02B2EC` and `0x8C02CADE` also reached from the manager.
  - An operation starts in three steps: `0x8C0302E0(drive)` checks the drive is free, `0x8C0302F0(drive, operation)` records the operation, and `0x8C030300` sets it going. The callback reports its end. `0x8C02F496` starts operation 18; `0x8C02F45A`, behind `0x8C02FDC4`, starts operation 1.
  - `0x8C030794` refuses a mount (`0xFFFFFF00`) unless the library is ready, the buffer is not null, and the size covers (FAT blocks + directory blocks + 1) × 512 + 32. Both block counts come from tables at `0x8C0451DC` ({1, 2, 4, 8}) and `0x8C0451EC` ({13, 30, 60, 113}), by the unit's capacity: 7,712 bytes for a 128 KiB unit.
  - The unit's layout comes through the peripheral layer's `0x8C03991C`, which reads its 16-bit fields with a plain load. The reader is a function pointer at `[0x8C37EE14] + 12`; here it is `0x8C0398FA` (`add r5,r4; mov.w @r4,r1`). `0x8C033B8C` then requires the last block to be 255, 511, 1023 or 2047, the same as the root block's number, with the FAT and the directory inside the unit. When the check fails, operation 18 ends with `-125` (`0xFFFFFF83`), and the manager asked for `-125 × 512 + 32` bytes. That was the first sign that Katana's unit sent those fields in the wrong byte order.
- **The peripheral library** puts five one-word NOP descriptors in front of its first request to a unit, in the same DMA list as the controller's. Katana's walk now [reads them as such](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/maple.md#the-descriptor-list).

## What the calls are

From `KR_CALLS` on the baseline, 15 December 2026: the `retry` case's first 780 frames without a unit, and `tools/check_saves.py`'s two runs on a new unit (create, then load). "From" is the return address. The readings were then checked against the library's own code; [Katana's notes](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/backup.md) have each call's contract as the native library keeps it.

| Address | From | When | Arguments seen | Answer | Reading |
| --- | --- | --- | --- | --- | --- |
| `0x8C02F1B4` | `0x8C0B89B8` | once, at start-up | `0x7A`, `0xFF`, `0`, `0x8C0B9100` | `0` | initialise; the last argument is the manager's callback |
| `0x8C02F43C` | `0x8C0B910A` | inside the above | `0x8C0B91A0`, `0x8C02F30C`, `0x240`, `0x240` | `0x74` | registers the handler `0x8C0B91A0`, told when an operation ends |
| `0x8C02F442` | `0x8C0B9112` | inside the above | `0x8C0B92C0`, `0x8C37CDFC`, `0x80`, `0x8C37CDFC` | `0x78` | registers `0x8C0B92C0`, told each step of an operation (drive, operation, step, steps: 17 steps to mount); it keeps them in the drive's record |
| `0x8C02AE88` | `0x8C0B92FA` | at start-up, then again | `n`, `n`, … for `n` = 1, 2, 7, 8, 13, 14, 19, 20 | `0` | per expansion socket: unit numbers 1 and 2 of each port, ports six apart |
| `0x8C02F496` | `0x8C02F39C` | with a unit: once, when the library sees it | drive 0 | `0` | starts operation 18, the unit's size; finished, the handler gets 15 |
| `0x8C02FDC4` | `0x8C0B8B72` | the scan, one drive every five frames | drive 0 to 7, a buffer, its size, `0` | `0xFFFFFF00`; with a unit, `0` for drive 0 | mount (operation 1): with a unit, drive 0 gets a 7,712-byte buffer; the others get no size and are refused |
| `0x8C02F5C4` | `0x8C0B9232`, `0x8C0B926E` | as a mount, a save or a load ends | drive, the record + 20 (`0x8C21CCA8`) | `0` | fills the drive's figures in the manager's record |
| `0x8C02F620` | `0x8C060D06` | before the offer, and at the load | drive, a list of 200 entries (`0x8CB57820`), 200, … | `0xFFFFFF05` with no file; `0` | find the first file: one 26-byte entry |
| `0x8C02F64E` | `0x8C060D28` | after a first file is found | drive, the next entry (`0x8CB5783A`), `0x33`, `1` | `0xFFFFFF05` | find the next file: there is none |
| `0x8C02CADE` | `0x8C0B8ABC` | Yes to the offer | a record on the stack, "SWDEMOLI.TIO", the file's image (it begins "SW Demolition"), 6 | `0` | prepares the save |
| `0x8C02FBC8` | `0x8C0B8AE2` | then | drive, "SWDEMOLI.TIO", the image, 6 | `0` | save, operation 12: the handler gets 12 and 0 once the six blocks are written and read back |
| `0x8C02FB70` | `0x8C0B8A68` | the load | drive, "SWDEMOLI.TIO", a buffer (`0x8C203CBC`), `0` | `0` | load, operation 11: the handler gets 11 and 0, and the game says the save loaded |
| `0x8C02F4D6` | `0x8C0B8BC0` | without a unit after the prompt; with one after the save | drive 0 to 7, … | `0` for a mounted drive, otherwise `0xFFFFFF01` | unmount: the manager then frees the work area (read from the code: −1 if the drive is busy; `0xFFFFFF01` if it was never given one) |

Not called in these runs: `0x8C02F29A` (stop: −1 while a drive is busy), `0x8C02F8FA` (delete, operation 7), `0x8C02ADD8`, `0x8C02AF3C`, `0x8C02B2EC`. The game's code calls the library only through the manager, apart from the file search, which the front end calls itself. `0x8C02ADD8`, `0x8C02AE88` and `0x8C02AF3C` belong to another library, the one for a Visual Memory's screen; Katana's unit has none.

## The plan

1. **Done: the baseline unit**, Andrei's choice. The game finds it, creates its save and loads it, and the reference cases are unchanged.
2. **Done: each call's contract**, from the library's own code and the manager's use of it ([Katana's notes](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/backup.md)).
3. **Done: a native save library in Katana**, working on the same units without the bus. `tools/check_saves.py --native` gives the same unit, byte for byte, and fails if anything about storage goes over the bus. The memory unit model stays: it is the reference, and the peripheral library still sees the unit in its socket through it.
4. **Original opt-in tests.** The startup cases keep running without a unit. The tenth Windows build (`play-textures.bat`) introduced the native library on Andrei's PC and shared the ninth build's `saves` folder. See [saving after a match](#saving-after-a-match) for the later native test.
