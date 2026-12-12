# Reading the EXP containers

The [US V1.001 manifest](../data/disc-files-us-v1.001.tsv) lists ten EXP files on track 15. The [inspector](../tools/inspect_exp.py) reads their extents from a local data track, checks each SHA-256 digest and reports counts, offsets and lengths as one JSON record per file. It never extracts the payloads. After [exporting the tracks](startup.md), run

```sh
python -B tools/inspect_exp.py ../dc-work/tracks/track15.iso
```

The byte offset of a file in that track is `(LBA - 375479) * 2048`. In each record, `offset` locates the form header relative to the start of the EXP, `size` includes the header, and `bin_offset` locates the first byte of its BIN payload. The offsets in `tables` are relative to that payload. These checks describe the observed version. Other releases may differ.

## Outer structure

Each file is one `FORM` of type `TERR`. Four-byte names precede big-endian byte lengths. A length excludes the eight-byte header and the zero byte following an odd-length payload. A form includes its four-byte type in the length. The reader at `0x8C079480` handles form headers and padding. The test at `0x8C079514` recognizes `FORM`. The type on disc alone does not establish that the game checks for `TERR`.

In all ten files, the four big-endian 16-bit fields at payload offsets 2, 4, 6 and 8 of the top-level `HEAD` equal the observed counts of `XRTP`, `JUNC`, `XOBF` and `OBJ ` respectively. The level header handler at `0x8C06B440` receives a length of 28 from `PR=0x8C06D1E6`. Cloud City demonstrates why the junction count cannot stand in for the number of `RSEG` records.

| File | Bytes | JUNC | RSEG | OBJ | OBJ with BSPI | XOBF | XOBF with SND |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `YAVIN4.EXP` | 1,799,840 | 61 | 61 | 78 | 34 | 1 | 1 |
| `NABOO.EXP` | 2,652,802 | 40 | 40 | 165 | 106 | 1 | 1 |
| `MOSEISLY.EXP` | 2,636,648 | 56 | 56 | 166 | 130 | 1 | 1 |
| `HOTH.EXP` | 2,552,318 | 67 | 67 | 74 | 26 | 1 | 1 |
| `DETHSTAR.EXP` | 2,844,672 | 64 | 64 | 124 | 91 | 1 | 1 |
| `DESERT.EXP` | 2,384,336 | 93 | 93 | 78 | 37 | 1 | 1 |
| `DAGOBAH.EXP` | 2,113,586 | 58 | 58 | 69 | 30 | 1 | 1 |
| `CLOUDCTY.EXP` | 2,370,236 | 79 | 80 | 144 | 91 | 1 | 1 |
| `COMMON.EXP` | 7,174,976 | 0 | 0 | 0 | 0 | 15 | 14 |
| `SHELL.EXP` | 4,115,708 | 0 | 0 | 0 | 0 | 5 | 2 |

Each of the 898 object forms contains a `HEAD`. Of those, 545 also contain `BSPI`. The level reader at `0x8C06C620` calls the object reader at `0x8C06BF00` with return address `0x8C06C9E6`. The object's own header reaches `0x8C06B740` from `0x8C06BFA8`. The [arena checks](arenas.md) compare the number of actual calls with the independent file counts.

## Selected bundles

Each of the 28 `XOBF` forms has a `BIN ` followed by `ANM `. Twenty-four also contain `SND `. A trailing space in a four-byte name is significant. The loader at `0x8C079720` receives a filename in R4, a result table in R5 and a mask in R6. It separates bit 31 at `0x8C079734`–`0x8C079744`, tests bit zero at `0x8C0797C4` and shifts the remaining mask at `0x8C0797FA`. The selected path calls `0x8C0795C0` with the form's length minus the four-byte type. The high bit becomes a separate flag in R5. The meaning of that flag remains open.

In the `frames` case the first call comes from `PR=0x8C06A370` with R4 pointing to `0x8C0DCA14` and mask `0x7FFFFFFF`. All five shell bundles reach the parser. The second call comes from `PR=0x8C050798` with filename pointer `0x8C0DA6EC` and mask `0x80000157`. Only bundles 1, 2, 3, 5, 7 and 9 of COMMON reach it. Indices here start at one. The level contributes one more bundle from `PR=0x8C06B506`.

The twelve calls to the bundle reader alternate with twelve calls to `0x8C05D580` from `PR=0x8C079674`. Verify the sizes and order with the [bounded argument trace](https://github.com/CodaLilitari/katana-recomp/blob/d56eec7c04731d6d44859ab37a0c8d67c097b192/docs/headless.md) or run the arena checker. The checker compares the actual R4 and R5 arguments with the selected records and checks coverage of every sector they span. Reading a sector alone does not imply using every record in it.

## Inside BIN

The first 24 bytes describe **three little-endian count and offset pairs**. Each offset identifies an array of 32-bit offsets relative to the array's own start. In all 84 tables the first record begins after `count + 1` words. Boundaries increase strictly. The extra word marks the next table or the end of the BIN payload. The inspector verifies these bounds before traversing each table.

The reader rebases entries using the table address at `0x8C05D5D6`, `0x8C05D72C` and `0x8C05D762`. The third loop explicitly includes the extra entry. The first loop also fixes offsets inside records at `0x8C05D5DE`. This supports a structured resource interpretation for the observed loads. No transfer of control into a BIN payload was identified in that reader. Neither the layout checks nor the function watches exclude executable data elsewhere or prove how every record is used.
