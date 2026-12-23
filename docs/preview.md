# Inspect an offline frame

The headless build can now reconstruct one render request from a script. It produces a **640 × 480 CPU preview** from your own US V1.001 inputs. You can save one PNG or compare the results of several scripts in an offline browser page. No disc content or images are included here.

There is no live display or sound. This checks a selected set of commands and textures. Accuracy against Dreamcast video output, real-time performance and playable matches remain open.

## First capture

Follow [Build once](startup.md#build-once) with the current Katana submodule. In an existing checkout, update the submodule and rebuild the runner. Substitute the executable path printed by the build for `PATH_TO_RUNNER`. Use an existing work directory outside Git and a new output name.

```sh
python -B tools/check_preview.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --output ../dc-work/desert.png
```

The default case is `frames`, the Desert level loop. The case called `desert` stops on the earlier loading path. Omit `--output` to verify the RGB digest entirely in memory. A normal single-case result reports `"reference": "match"` and the counters below.

For a [selection preview before the black request](#inspect-the-selection-transition), use `--case select --request 2603` and choose a new output path. This still checks the full script and the structure of the image. It reports `"reference": "custom"` because the saved image hashes cover only the final request. The request number counts writes to the render-start register from boot, independently of the controller clock. The final request is the upper limit for that script.

## Compare captures locally

```sh
python -B tools/check_preview.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --suite all --gallery ../dc-work/frames.html
```

Open `frames.html` in a browser. It embeds all the PNGs and comparison code in one file. No server, network or package install is needed. The file contains private game captures, so keep it outside source control and public shares.

- **Single** shows one capture and its measurements. Choose a thumbnail or use the arrow keys to move between scripts.
- **Wipe** places A on the left and B on the right. Move the slider to compare the same part of the screen.
- **Difference** displays the absolute difference in each RGB channel. Identical pixels appear black. The count includes any pixel with a change in at least one channel. Counters alongside the image always describe A.

Try `--suite arenas` for eight level loops, `--suite motion` for coasting, Up and Up + Right, or `--suite startup` for nine early cases including pause and resume. Omit `--gallery` for a report consisting only of JSON lines. Output files are created after the requested comparisons succeed, with exclusive creation to prevent overwrites. The default diagnostic timeout is 60 seconds per case. Use `--timeout` to raise it on slower machines.

## From input to pixels

[Compare the Desert response](motion.md#when-the-images-change) to see where steering first changes the image. The check uses 16 requests per run, including the nine consecutive requests where all three images still match. It verifies the selected pixels and the timing of position samples without writing images to disk.

## Inspect the selection transition

The final `select` request writes 2,150 pixels, all black. To find an earlier image with visible content, compare requests 2,603 and 2,604. These commands print the measurements and keep the images in memory. Add `--output` with a different unused PNG path for each image if you want to view them.

```sh
python -B tools/check_preview.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --case select --request 2603
python -B tools/check_preview.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --case select --request 2604
```

The [second selection script](startup.md#cd-audio-and-selection) delays the last A press by 30 virtual frames. Try `--case select1` with the request numbers in the second column. Both scripts produce the same RGB hashes at these paired checkpoints.

| `select` request | `select1` request | Virtual frames, respectively | Nonblack pixels | RGB SHA-256 prefix |
| ---: | ---: | ---: | ---: | --- |
| 2,603 | 2,633 | 3,059 and 3,089 | 267,264 | `e6bfe0ba5cdb` |
| 2,604 | 2,634 | 3,070 and 3,100 | 0 | `0b150fd32588` |
| 2,605 | 2,635 | 3,071 and 3,101 | 281 | `0b5880e541d4` |

In each script, the first two rows show consecutive requests 11 virtual frames apart. Each frame number is the request cycle divided by 3,333,333 and rounded down. Using the same request number in both scripts can compare different moments. At request 2,604, `select1` still has 291,706 nonblack pixels at frame 3,060.

We compared `select` requests 2,598–2,613 with `select1` requests 2,628–2,643 using [Katana fa04d7c](https://github.com/CodaLilitari/katana-recomp/commit/fa04d7c2d934e4add3d21c8699b96b1d156c2491) on Windows Clang 20, Linux GCC 15 and Linux Clang 21. All 16 pairs matched in RGB and render counters, 30 virtual frames apart. This comparison covers only that interval. It cannot identify a selected character or tell us what a physical display showed between requests.

## Measurements

Windows Clang 20, Linux GCC 15 and Linux Clang 21 matched on all 21 final requests with [Katana 4778a50](https://github.com/CodaLilitari/katana-recomp/commit/4778a50ec1a8f1362c9b955c0e843dc59f54696b). Each request selected two segments and 600 region headers, with 300 tiles in the grid. The table records a single request per script. The [graphics survey](graphics.md) counts the whole run.

| Script | Request | Triangles | Textured samples | Pixels written | Nonblack pixels | RGB SHA-256 prefix |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| `logos` | 1,733 | 14 | 149,760 | 149,280 | 174,160 | `43281211a5ff` |
| `retry` | 69 | 366 | 345,216 | 307,200 | 213,048 | `d19c14ff57a8` |
| `shell` | 2,693 | 1,365 | 565,269 | 307,200 | 304,436 | `57b11f9460d1` |
| `select` | 2,683 | 16 | 2,150 | 2,150 | 0 | `0b150fd32588` |
| `select1` | 2,683 | 16 | 74,558 | 74,558 | 373 | `99b5f57f10d3` |
| `desert` | 2,994 | 52 | 5,460 | 41,535 | 1,504 | `4d14a50ee3fc` |
| `frames` | 3,785 | 10,181 | 506,779 | 306,081 | 306,072 | `ccde7ad48027` |
| `pause` | 3,784 | 9,646 | 477,535 | 306,081 | 306,053 | `8902ef56a171` |
| `resume` | 3,783 | 9,555 | 499,155 | 306,081 | 306,066 | `bd2886c27fce` |
| `hoth` | 3,730 | 10,996 | 440,650 | 306,081 | 306,012 | `14420d535751` |
| `naboo` | 3,767 | 9,619 | 466,827 | 306,081 | 306,071 | `dc52bc487ab2` |
| `deathstar` | 3,768 | 9,207 | 504,483 | 306,081 | 263,958 | `4286b73b98de` |
| `dagobah` | 3,702 | 12,694 | 1,216,314 | 306,081 | 273,832 | `be470f3776b5` |
| `moseisley` | 3,798 | 10,839 | 585,069 | 306,081 | 306,019 | `1068bf69ea5c` |
| `yavin4` | 3,722 | 12,512 | 567,068 | 306,081 | 305,713 | `989643dbe20a` |
| `cloudcity` | 3,784 | 12,376 | 627,382 | 306,081 | 305,975 | `92d60741432f` |
| `frames1` | 3,821 | 9,760 | 479,845 | 306,081 | 306,067 | `f86dade5720e` |
| `right2450` | 3,784 | 10,590 | 518,240 | 306,081 | 306,071 | `f8b77c71240c` |
| `right2700` | 3,789 | 10,109 | 492,344 | 306,081 | 306,072 | `98be148619f4` |
| `drive` | 3,785 | 7,456 | 544,347 | 306,081 | 306,065 | `e2208170bbe0` |
| `steer` | 3,785 | 11,227 | 475,735 | 306,081 | 306,069 | `26f7cb4ab2c4` |

A triangle counts before culling, clipping or depth rejection. Textured samples include overdraw. Pixels written count distinct primary pixels inside the write clip. Nonblack pixels include the background, so their count can exceed the number written by geometry. See [Katana's counter definitions](https://github.com/CodaLilitari/katana-recomp/blob/4778a50ec1a8f1362c9b955c0e843dc59f54696b/docs/preview.md#how-to-read-the-numbers).

### The final frames after 14 December

[Katana ca86a98](https://github.com/CodaLilitari/katana-recomp/commit/ca86a98) changed what the game sees of its own sound, and with it [every recorded run but `logos`](startup.md#the-references-changed-on-14-december-2026). For the frames that means:

- **19 of the 21 final images are unchanged**, the same RGB digest as in the table above. Their metadata digests are new because the capture cycle is part of them and moved by a few cycles.
- **`cloudcity` and `right2450` end on a later request**, because those runs now draw 9 and 1 more frames in the same time. Their rows are now:

| Script | Request | Triangles | Textured samples | Pixels written | Nonblack pixels | RGB SHA-256 prefix |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| `cloudcity` | 3,793 | 12,417 | 636,944 | 306,081 | 305,936 | `f915d073b8f4` |
| `right2450` | 3,785 | 10,594 | 517,921 | 306,081 | 306,063 | `c618343288db` |

`cloudcity` now drops two strips in its final request, not five. Measured on Linux with GCC 13.3 only; the three-compiler agreement above was for the earlier references.

### The final frames after 23 December

The runs moved again when Katana's system bus got the revision of the console's last chip ([startup.md](startup.md#the-references-changed-on-23-december-2026)). 20 of the 21 final images are still the same picture. `cloudcity` draws six more frames in the same time, so it ends on another one:

| Script | Request | Triangles | Textured samples | Pixels written | Nonblack pixels | RGB SHA-256 prefix |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| `cloudcity` | 3,799 | 12,357 | 623,432 | 306,081 | 306,005 | `f7c15114d1cd` |

It drops four strips in that request.

### The `logos` reference changed on 14 December

The `logos` image pinned on 12 December (`f3b652417793`) was wrong: every coded block of the movie frame was flat green. All three builds agreed on it because they shared the cause. [Katana 37f8f3a](https://github.com/CodaLilitari/katana-recomp/commit/37f8f3a) corrected the word order of the SH-4's 64-bit `FMOV` (a pair of singles with `FRn` at the lower address), which Sofdec's inverse DCT relies on when it loads its matrix, and the three logo movies now show the LucasArts, Activision and Luxoflux logos. The other 20 images and all 21 [startup summaries](startup.md#compare-a-full-report) are unchanged by the fix. The new `logos` digest was first produced on Linux with GCC 13.3. Coda confirmed it on 14 December with a fresh Windows build (x86-64 Clang 20.1.8, OpenDemolition `90ed9a2`, Katana `3c77a81`): `check_preview.py --suite all` passed there for all 21 cases.

### Reading the exceptions

- `frames` selected request 3,785 at cycle 15,499,713,964. It covered 750,013 samples, rejected 59,486 on depth and made 690,527 fragment writes. The inclusive framebuffer clip of 0–638 by 0–478 accounts for the 306,081 distinct pixels written. The blank outer edges are part of the fingerprint.
- None of the 21 final requests reported an invalid parameter, an invalid interpolated depth or a missing texture sample. Two strips in `dagobah` and five in `cloudcity` were dropped. A separate count at the [end-of-strip check](https://github.com/CodaLilitari/katana-recomp/blob/4778a50ec1a8f1362c9b955c0e843dc59f54696b/runtime/src/kr_geometry.c#L286-L317) found that all seven ended after two vertices. Both Dagobah strips used the translucent list. All five Cloud City strips used the opaque list. The reason the game submits them remains open.
- The three [motion controls](motion.md) have distinct frame hashes. A pixel difference alone cannot identify camera motion, a particular object or a physics error.

### What a match means

[The checker](../tools/check_preview.py) verifies the boot file, track layout and data tracks, then runs [the same case](../tools/check_startup.py) with store-queue tracing and texture probes. It compares the ordinary report to the [original summary hashes](../data/summary-sha256-us-v1.001.json). In a standalone `steer` run the other two trajectories are absent, so the [preview references](../data/preview-us-v1.001.json) also contain the digest without the three-way comparison. The full suite checks the comparisons.

The preview reader validates the binary stream, digest and counters. `rgb_sha256` covers top-down RGB bytes without a header. `metadata_sha256` covers the complete decoded preview record, including both fingerprints, serialized by [the summary digest function](../tools/compare_runs.py) before adding `case` or `reference`. PNG compression and the viewer layout do not enter either hash.

A match demonstrates repeatability with the pinned implementation. It cannot rule out a shared renderer error. Known limitations include approximate sampling and color arithmetic, the largest mip level only, skipped modifier effects and the absence of guest framebuffer writes or scanout. See the [renderer limits](https://github.com/CodaLilitari/katana-recomp/blob/4778a50ec1a8f1362c9b955c0e843dc59f54696b/docs/preview.md#limits-and-checks).
