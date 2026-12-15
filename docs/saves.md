# Saves

Demolition saves to a memory unit (VMU). The port will keep that file on disk, through a native replacement of the save library at the calls the game makes. That fits the [design](library-boundary.md#order): no memory unit modelled on the controller bus. This page is the research so far; nothing is replaced yet.

## What the game saves

| | |
| --- | --- |
| File name on the unit | `SWDEMOLI.TIO` (string at `0x8C0DB718`) |
| Descriptions | "Star Wars Demolition" (`0x8C0DB728`) and "SW Demolition" (`0x8C0DB740`) |
| Size | 6 blocks free are required: "A VMU with at least 6 empty blocks is required for saving." |
| Slots | Eight: ports A to D, expansion sockets 1 and 2 ("Port %c Expansion Socket %d") |

The game's own messages about units, among them the prompt every run sees ("No VMU detected or none selected"), sit at `0x8C0DB249`–`0x8C0DCE70`.

## Who does what

- **The front end's state machine** (`0x8C06A7C0`) clears an eight-slot table (`0x8C05F580` per slot: 36 bytes each at `0x8C214248`) and, when the scan finds no unit, opens the prompt (`0x8C05FEC0`, from `0x8C06AC5A`).
- **The save routine** (`0x8C0610A0`) builds the file with both descriptions. `0x8C061020` looks for `SWDEMOLI.TIO` in a slot's file list: up to 200 entries of 26 bytes, the count at `0x8C20490C + 4 × slot`, the list's address at `0x8C0EC9D0 + 4 × slot`, compared with `strcmp` (`0x8C0CD504`).
- **The game's memory-unit manager**, 48 functions from `0x8C0B8200` to `0x8C0B9620`, calls the save library. The string "SAVEFILE" (`0x8C0DF080`) is used there too (`0x8C0B90A0`).
- **The save library** itself sits at the end of the Shinobi block: `0x8C02F1B4` to `0x8C02FDC4`, with `0x8C02ADD8`, `0x8C02AE88`, `0x8C02AF3C`, `0x8C02B2EC` and `0x8C02CADE` also reached from the manager.

## What the calls are, so far

From `KR_CALLS` on the baseline in the `retry` case (no unit present), 15 December 2026. The roles are readings from when and how each is called, not established names.

| Address | Called from | When | Arguments seen | Answer | Reading |
| --- | --- | --- | --- | --- | --- |
| `0x8C02F1B4` | `0x8C0B89B8` | once, at start-up | `0x7A`, `0xFF`, `0`, `0x8C0B9100` | `0` | initialise; the last argument is the manager's callback |
| `0x8C02F43C` | `0x8C0B910A` | inside the above | `0x8C0B91A0`, `0x8C02F30C`, `0x240`, `0x240` | `0x74` | registers a handler (`0x8C0B91A0` is a manager function) |
| `0x8C02F442` | `0x8C0B9112` | inside the above | `0x8C0B92C0`, `0x8C37CDFC`, `0x80`, `0x8C37CDFC` | `0x78` | the same for a second handler |
| `0x8C02AE88` | `0x8C0B92FA` | at start-up, then again | `n`, `n`, … for `n` = 1, 2, 7, 8, 13, 14, 19, 20 | `0` | per expansion socket: unit numbers 1 and 2 of each port, ports six apart |
| `0x8C02FDC4` | `0x8C0B8B72` | the scan, one drive every five frames | drive 0 to 7, a buffer, `0`, `0` | `0xFFFFFF00` | mount, or query a drive: no unit |
| `0x8C02F4D6` | `0x8C0B8BC0` | after the prompt, each drive | drive, … | `0xFFFFFF01` | a second query per drive |

Not called in these runs: `0x8C02F29A`, `0x8C02F5C4`, `0x8C02F8FA`, `0x8C02FB70`, `0x8C02FBC8`, `0x8C02CADE`, `0x8C02ADD8`, `0x8C02AF3C`, `0x8C02B2EC`. With no unit the game never reads or writes a file, so the file calls are among these.

## The plan

1. **Each call's contract**, from the library's own code and the manager's use of it: arguments, answers, error codes, and how completion is reported. The callback given at start-up suggests the library reports finished operations asynchronously.
2. **A native backup library in Katana** (`runtime/lib`, beside the [file library](files.md)), keeping each unit as a file on disk. The game's table maps the entry points to it, as `native/files-us-v1.001.csv` does for files.
3. **Opt-in, like the file library.** With a unit present the game stops showing the prompt, so every reference case would change. The startup cases stay on the baseline; new cases cover finding a unit, saving after a match, and loading at start-up.
4. **Checks:** the file written matches what the game builds in memory, a saved game loads back, and the eight slots behave as on the console (a unit in one socket of each port).
