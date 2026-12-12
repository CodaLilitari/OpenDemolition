# Input, vehicle and camera checks

The Desert level loop responds to sustained input. The three runs below start with the same controller script, then separate at frame 4,000. Player and camera position samples match before that change. Windows Clang 20 and Linux GCC 15 produced identical position traces for each script with [Katana 6888cf7](https://github.com/CodaLilitari/katana-recomp/commit/6888cf75c96f0041729e7e839279278fe6e9e72b).

## Reproduce it

Follow [the startup guide](startup.md) using your own US V1.001 files. Rebuild the trace executable when updating the submodule. Run all three cases to enable the comparison.

```sh
python -B tools/check_startup.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --suite motion
```

| Case | Additional input | Mask on frames 4,000–4,349 |
| --- | --- | --- |
| `frames` | none after the confirmation | `0000` |
| `drive` | Up | `0010` |
| `steer` | Up and Right | `0090` |

Each run uses the ten-frame A press at 3,850 to leave the post-load gate. The control can coast after that press. The two longer inputs return to neutral at 4,350. The [Maple masks](https://kos-docs.dreamcast.wiki/controller_8h_source.html) identify buttons. The effect on the game is inferred from its own controller and transform paths.

## Reading the graph

![Vehicle separation from the control across 792 sample visits. Up peaks after release and ends at 59.81 units. Up plus Right finishes at 14.07 units.](images/desert-motion.png)

The shaded interval begins at visit 143. Visit 493 is the first sample after release. These are one-based visits to the sampling routine. The controller script uses virtual frames 4,000 and 4,350 for the same two events. Both lines first leave zero at visit 150.

For each visit, take the first three position values in each run and compute the Euclidean distance to the corresponding control position. The control vehicle keeps moving, so a falling line means the two positions are getting closer. The graph measures separation in game coordinates. It cannot tell you how far either vehicle traveled.

This report uses a Windows rerun with [Katana 053383d](https://github.com/CodaLilitari/katana-recomp/commit/053383d1996b8b2882cc6fcf7f93b7f1c9f26555). The three sample hashes matched the [results below](#what-changed). The checker keeps per-visit values in `paths` during the [motion suite](../tools/check_startup.py) and prints a summary. The two comparison rows against the control give numerical checkpoints for the graph.

## Choosing the samples

- At `0x8C083740` with `PR=0x8C083034`, the first player object is in R4 and the controller structure is in R5. A local probe saw `0x8C6E6FC0` and `0x8C1E9468` in Desert. The same object pointer was in the first slot at `0x8C20C150`. R5 + 8 holds mapped actions. During the held input the low half was `0100` for Up and `0900` for Up and Right. The steering field at object offset `0xD8` changed in the latter run.
- The instructions at `0x8C074068`–`0x8C07407A` copy three words from object offsets `0x74`–`0x7C` to `0x50`–`0x58`. The pair test at `0x8C075E40` uses the latter coordinates. The view path at `0x8C075100` copies a transform to `0x8C20BF74`. Its translation starts at `0x8C20BFA4`. The vehicle and camera labels describe inferred roles.
- The [sampler](../tools/motion.py) reads both triplets at `0x8C07F840` with `PR=0x8C05034E`. Its [Katana trace setting](https://github.com/CodaLilitari/katana-recomp/blob/6888cf75c96f0041729e7e839279278fe6e9e72b/docs/headless.md#sampling-a-position) is `KR_WATCH_VEC=8c07f840:r4+00000050,8c07f840:8c20bfa4`. It checks addresses, order and finite coordinates. The pointer is specific to this Desert setup. Other levels can allocate the same object at a different address.

## What changed

Each run entered the frame routine 793 times and reached the sample site 792 times before the cycle stop. Compare matching visits. The per-visit clock can differ after the input change. The table gives straight-line separation between positions in game coordinates, with no conversion to physical units. The held measurement is visit 451. The final measurement is visit 792.

| Comparison | First differing visit | Held vehicle | Held camera | Final vehicle | Final camera |
| --- | ---: | ---: | ---: | ---: | ---: |
| Control and Up | 150 | 48.9314 | 48.3975 | 59.8081 | 59.9378 |
| Control and Up + Right | 150 | 7.1061 | 7.3544 | 14.0723 | 9.4632 |
| Up and Up + Right | 152 | 55.5824 | 53.8722 | 71.9935 | 68.0275 |

The checker requires a common prefix, a first difference during frames 4,000–4,019 and at least one unit of separation in both triplets during the hold and after release. It also reports a SHA-256 over all samples. Each sample contributes the three player words then the three camera words, most significant byte first. The hash excludes cycle numbers. With Katana 6888cf7 the Windows and Linux hashes agreed even though the `steer` stop cycles differed by three (15,500,004,825 and 15,500,004,828).

| Case | SHA-256 of position words |
| --- | --- |
| `frames` | `18484c644e39c040255c7953ed096202146bc53dc6858aadfcdf0ff2cca500a2` |
| `drive` | `08571aff05069bfab282cd4700f6380f330687eac3bb432b307663e8154e86ba` |
| `steer` | `915393f96903b719ce5400aa7a7815bf116fa67cd214ed2d2d0e98111a10dcef` |

After the [FSCA retest](arenas.md#cross-platform-retest) with [Katana 053383d](https://github.com/CodaLilitari/katana-recomp/commit/053383d1996b8b2882cc6fcf7f93b7f1c9f26555), all three hashes remained unchanged. Both builds stopped at cycle 15,500,004,825 for `steer`.

These observations establish an input-dependent change in two transforms. The [offline viewer](preview.md#compare-captures-locally) can compare the three final requests with `--suite motion`. Neither these measurements nor the preview establish collision fidelity, camera quality or agreement with console physics.
