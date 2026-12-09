# Disc notes: US V1.001 (T23003N)

Everything here was read from the image whose hashes are in [data/known-files.json](../data/known-files.json), with `tools/swd_disc.py`. Guesses are marked as guesses.

## Image

The reference image is a CHD v5 (`Star Wars - Demolition v1.001 (2000)(Lucas Arts)(US)[!].chd`, SHA-256 `d9094c2b…6256b7`). Its hunks are 19,584 bytes (8 frames of 2,352 + 96 bytes), 68,645 of them, compressed with `cdlz` (32,902 hunks), `cdzl` (9,495) and `cdfl` (20,506, the audio tracks); 5,742 hunks are references to identical hunks. katana-recomp's `tools/chd.py` checks decoded hunks against the CRC16 stored in the map, after restoring the sync pattern and P/Q parity that chdman strips.

## Tracks

| Track | Type | First LBA | Frames | Notes |
| --- | --- | --- | --- | --- |
| 1 | data | 0 | 756 | single-density area; 150 of the frames are padding |
| 2 | audio | 756 | 44,244 | 43,718 of the frames are padding that chdman stores so track 3 lands on LBA 45000 |
| 3 | data | 45000 | 164,763 | high-density area; IP.BIN and the ISO 9660 descriptors |
| 4–14 | audio | 209763 … 362168 | 10,576 … 18,635 each | 11 CD audio tracks, the music (guess: one per arena plus menus) |
| 15 | data | 375479 | 173,671 | the rest of the file system, at the outer edge |

Gotcha for anyone mapping LBAs to CHD frames: each track's `FRAMES` count already includes its `PAD` frames, so physical LBAs run on from track to track, but chdman also rounds every track up to a multiple of 4 frames inside the CHD. From track 4 on, the CHD frame index is therefore a few frames ahead of the LBA (katana-recomp's `tools/gdrom.py` keeps both).

## IP.BIN

| Field | Value |
| --- | --- |
| Hardware ID | `SEGA SEGAKATANA` |
| Maker ID | `SEGA ENTERPRISES` |
| Device info | `39A7 GD-ROM1/1` |
| Area symbols | ` U` (North America only) |
| Peripherals | `0799A10` |
| Product number | `T23003N` |
| Version | `V1.001` |
| Release date | `20001101` |
| Boot file | `1ST_READ.BIN` |
| Company | `SEGA LC-T-230` |
| Title | `STAR WARS DEMOLITION` |

## File system

Volume ID `SW_DEMOLITION`; 208 files, 356,224,804 bytes. Directory records hold absolute LBAs, and both data tracks hold files: `1ST_READ.BIN` is the last file on the disc (LBA 547138, track 15). The full list with sizes and SHA-256 is [data/disc-files-us-v1.001.tsv](../data/disc-files-us-v1.001.tsv).

| Path | What it is |
| --- | --- |
| `1ST_READ.BIN` | the boot executable (below) |
| `AUDIO64.DRV` | AICA (ARM7) sound driver: begins with an ARM branch table; strings `1998,(C)SEGA ENTERPRISES` and a 2000.06.28 build date |
| `MIDIDA.DRV`, `STRSFX.KAT` | sound driver data and a sound-effect bank (guess, from Katana naming) |
| `CRILOGO.PVR`, `REFLECT.PVR`, `SHARED/FILLER.PVR` | PowerVR textures |
| `GAME.FNT`, `SHARED/HUD.FNT`, `SHELL/SLOGAN.FNT` | fonts (guess) |
| `WARNING.DA` | 883,648 bytes; the start-up warning screen (guess, from the name) |
| `LEVELS/*.EXP` | the 8 arenas. IFF-style containers, big-endian sizes: a `FORM` of type `TERR` whose `TITL` chunk holds the arena name (`Tatooine - Dune Sea` in `DESERT.EXP`) and whose `TEXT` chunk holds its description |
| `SHARED/COMMON.EXP`, `SHELL/SHELL.EXP` | the same `TERR` container with empty `TITL`/`TEXT` chunks, a `HEAD` chunk and a nested `FORM` of type `XOBF` holding a `BIN ` chunk (1,528,448 bytes in `COMMON.EXP`). What it holds is open, see below |
| `SHELL/RESOURCE.TBL`, `SHELL/LOAD.TBL`, `SHARED/HUD.TBL` | tables for the front end and HUD (guess) |
| `SHARED/SOUNDS.SND`, `SHELL/SOUNDS.SND` | sound banks (guess) |
| `SHELL/CREDITS.TXT` | credits text |
| `MOVIES/*.SFD`, `DEFEAT/*.SFD`, `VICTORY/*.SFD` | CRI Sofdec movies: logos, the intro (107 MB) and per-character endings |
| `SELECT1`–`4`, `DEFEAT1`–`4`, `VICTORY1`–`4` `/*.STA` | short per-character clips, two-letter character prefix; likely CRI streamed audio (guess). One `.STR`, `DEFEAT1/WVDF001.STR` |

### Is there code outside 1ST_READ.BIN?

The PlayStation version loads relocatable overlays. On the Dreamcast it is not settled yet. A crude count of `sts.l pr,@-r15` (`0x4F22`, the usual SH-4 function prologue) gives 2,838 in `1ST_READ.BIN`, 29 in `COMMON.EXP`, 10 in `SHELL.EXP` and 0 in `DESERT.EXP`. That points to little or no SH-4 code in the `.EXP` files, but it is not proof. The answer comes from the loader in `1ST_READ.BIN`: find the code that parses `FORM`/`XOBF`.

## The boot executable

`1ST_READ.BIN` (SHA-256 `5a2e46e7…efbace0f`) starts with six `nop`s and the usual Katana start-up code; offset `0x30` holds the string `Lib Handle Start`. Strings name the libraries linked in:

| Library | Evidence (strings in 1ST_READ.BIN) |
| --- | --- |
| Shinobi 1.68 | `Shinobi Library for Dreamcast Version 1.68`, `Copyright (C) 1998,2000 SEGA` |
| Kamui2 | `KAMUI2 Copyright (C) NEC Corporation 1999`, `KAMUI-Darkness Copyright (C) NEC Corporation 1999` |
| GD-ROM file system | `FSI Module: FSG / SHINOBI(GDFS)` |
| CRI ADX / ADXF | `ADXF Ver.5.55 Build:Sep 08 1999 21:25:47`, `ADXENC Ver.1.00 Build:Jan 28 2000 20:33:34` |
| CRI Sofdec | `CRI SFD  Ver.1.31 Build:Nov 26 1999 20:51:41`, `MPS Version 1.31 1999-11-26`, `MPV Version 1.31 1999-11-26`, `MWGSC Version 1.31 1999-03-09`, `CRI DCT Ver.1.18`, `CRI SFH  Ver.1.06` |
| VMU saves | `A VMU with at least 6 empty blocks is required for saving.` |

No Windows CE markers, so this is a Katana title. The CRI libraries print error strings that name their functions (for example `E9040803:can't get FAD of '%s'.(ADXF_LoadPartition)`), which gives free names for the symbol map once cross-references work.
