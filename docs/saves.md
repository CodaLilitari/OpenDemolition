# Saves

Demolition saves to a memory unit (VMU). On 15 December 2026 Andrei chose to do saves the way sound was done, on the baseline first. Katana's controller model now has a [memory unit](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/maple.md#memory-units), kept as a file on disk, under the game's own save library. The game creates its save there and loads it at the next start. A native replacement of the save library comes next. This unit is its reference, and `tools/check_saves.py` will compare the two file for file.

## Saving now

- **Play build:** `--memory FOLDER` keeps the units in that folder. `A1.bin` is the one in port A's first socket, made and formatted the first time. Without the option the game finds no unit.
- **Headless:** `KR_MAPLE_MEMORY=FOLDER`, the same folder rules.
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

`tools/check_saves.py RUNNER BOOT TRACKS` runs both starts on a fresh unit with a trace build, checks the file system the game wrote and that loading leaves it unchanged, and compares the unit with [`data/saves-us-v1.001.json`](../data/saves-us-v1.001.json): a digest of the whole image and one of the file's six blocks. The play build makes the same unit from the same choices, byte for byte. Nothing from the unit is committed. `tests/test_saves.py` checks the reading of the file system and of the logs without a disc.

## Who does what

- **The front end's state machine** (`0x8C06A7C0`) clears an eight-slot table (`0x8C05F580` per slot: 36 bytes each at `0x8C214248`). It opens a message box with `0x8C05FEC0`, which returns the choice: "No VMU detected" from `0x8C06AC5A`, the offer to create a save from `0x8C06ADDA` (text `0x8C0DCE70`, formatted with the port and socket), "loaded successfully" from `0x8C06ABD0` (text `0x8C0DCC34`).
- **The save routine** (`0x8C0610A0`) builds the file with both descriptions. `0x8C061020` looks for `SWDEMOLI.TIO` in a slot's file list: up to 200 entries of 26 bytes, the count at `0x8C20490C + 4 × slot`, the list's address at `0x8C0EC9D0 + 4 × slot`, compared with `strcmp` (`0x8C0CD504`).
- **The game's memory-unit manager**, 48 functions from `0x8C0B8200` to `0x8C0B9620`, keeps a 92-byte record per drive at `0x8C21CC94 + 92 × drive`. Its handler `0x8C0B91A0(drive, operation, result)` is the library's callback. When operation 18 finishes, the result is how many blocks of work space the drive needs; the manager allocates that many times 512, plus 32, and mounts the drive with `0x8C02FDC4(drive, buffer, size)` (`0x8C0B8B40`). Operation 1 finishing means the mount is done. The string "SAVEFILE" (`0x8C0DF080`) is used here too (`0x8C0B90A0`).
- **The save library** sits at the end of the Shinobi block: `0x8C02F1B4` to `0x8C02FDC4`, with `0x8C02ADD8`, `0x8C02AE88`, `0x8C02AF3C`, `0x8C02B2EC` and `0x8C02CADE` also reached from the manager.
  - An operation starts in three steps: `0x8C0302E0(drive)` checks the drive is free, `0x8C0302F0(drive, operation)` records the operation, and `0x8C030300` sets it going. The callback reports its end. `0x8C02F496` starts operation 18; `0x8C02F45A`, behind `0x8C02FDC4`, starts operation 1.
  - `0x8C030794` refuses a mount (`0xFFFFFF00`) unless the library is ready, the buffer is not null, and the size covers (FAT blocks + directory blocks + 1) × 512 + 32. Both block counts come from tables at `0x8C0451DC` ({1, 2, 4, 8}) and `0x8C0451EC` ({13, 30, 60, 113}), by the unit's capacity: 7,712 bytes for a 128 KiB unit.
  - The unit's layout comes through the peripheral layer's `0x8C03991C`, which reads its 16-bit fields with a plain load. The reader is a function pointer at `[0x8C37EE14] + 12`; here it is `0x8C0398FA` (`add r5,r4; mov.w @r4,r1`). `0x8C033B8C` then requires the last block to be 255, 511, 1023 or 2047, the same as the root block's number, with the FAT and the directory inside the unit. When the check fails, operation 18 ends with `-125` (`0xFFFFFF83`), and the manager asked for `-125 × 512 + 32` bytes. That was the first sign that Katana's unit sent those fields in the wrong byte order.
- **The peripheral library** puts five one-word NOP descriptors in front of its first request to a unit, in the same DMA list as the controller's. Katana's walk now [reads them as such](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/maple.md#the-descriptor-list).

## What the calls are, so far

From `KR_CALLS` on the baseline, 15 December 2026, in the `retry` case's first 780 frames: without a unit, then with a new one. The roles are readings from when and how each is called, not established names.

| Address | Called from | When | Arguments seen | Answer | Reading |
| --- | --- | --- | --- | --- | --- |
| `0x8C02F1B4` | `0x8C0B89B8` | once, at start-up | `0x7A`, `0xFF`, `0`, `0x8C0B9100` | `0` | initialise; the last argument is the manager's callback |
| `0x8C02F43C` | `0x8C0B910A` | inside the above | `0x8C0B91A0`, `0x8C02F30C`, `0x240`, `0x240` | `0x74` | registers the handler `0x8C0B91A0` |
| `0x8C02F442` | `0x8C0B9112` | inside the above | `0x8C0B92C0`, `0x8C37CDFC`, `0x80`, `0x8C37CDFC` | `0x78` | the same for a second handler, which records its arguments in the drive's record |
| `0x8C02AE88` | `0x8C0B92FA` | at start-up, then again | `n`, `n`, … for `n` = 1, 2, 7, 8, 13, 14, 19, 20 | `0` | per expansion socket: unit numbers 1 and 2 of each port, ports six apart |
| `0x8C02F496` | `0x8C02F39C` | with a unit: once, when the library sees it | drive 0 | `0` | starts operation 18, the unit's size; finished, the handler gets 15 |
| `0x8C02FDC4` | `0x8C0B8B72` | the scan, one drive every five frames | drive 0 to 7, a buffer, its size, `0` | `0xFFFFFF00`; with a unit, `0` for drive 0 | mount (operation 1): with a unit, drive 0 gets a 7,712-byte buffer; the others get no size and are refused |
| `0x8C02F4D6` | `0x8C0B8BC0` | without a unit, after the prompt, each drive | drive, … | `0xFFFFFF01` | a second query per drive |

Not called in these runs: `0x8C02F29A`, `0x8C02F5C4`, `0x8C02F8FA`, `0x8C02FB70`, `0x8C02FBC8`, `0x8C02CADE`, `0x8C02ADD8`, `0x8C02AF3C`, `0x8C02B2EC`. The runs that create and load the save use more of them; that is the next thing to log.

## The plan

1. **Done: the baseline unit**, Andrei's choice. The game finds it, creates its save and loads it, and the reference cases are unchanged.
2. **Each call's contract**, from the library's own code and the manager's use of it: the calls the create and load runs make, their arguments and answers, the operations and what the callback gets for each, and the error codes (`0xFFFFFF00`, `0xFFFFFF01`, `-125` so far).
3. **A native backup library in Katana** (`runtime/lib`, beside the [file library](files.md)), keeping each unit as the same kind of file. The game's table maps the entry points to it, as `native/files-us-v1.001.csv` does for files. `tools/check_saves.py` must then give the same unit, byte for byte, with the memory unit model switched off.
4. **Opt-in, like the file library.** The startup cases keep running with no unit. A run that saves after a match comes next.
