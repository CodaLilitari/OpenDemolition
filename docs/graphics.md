# Where the graphics commands go

The original comparison used [the US V1.001 startup cases](startup.md) with Katana [9b578b9](https://github.com/CodaLilitari/katana-recomp/commit/9b578b92250f89414eeca9228110692907d2011f). The [Katana graphics reference](https://github.com/CodaLilitari/katana-recomp/blob/9b578b92250f89414eeca9228110692907d2011f/docs/graphics-trace.md) describes the hardware sources, address mapping and exact counters. The measurements here are aggregate trace data from local inputs.

## Fixing clipping inputs

The CPU wrote to `0x7C00100C` with CCR set to `0x929`. That enables SH7750 operand cache RAM in normal index mode. The guest uses `0x7C002FC8`, loaded via the literal at `0x8C0BA0C4`, for temporary geometry state. At `0x8C0B9F76` it stores a pointer in that state. At `0x8C0B9CDE` the clipping path reads the pointer.

Previously the runtime ignored these writes. A private trace at cycle 2,114,930,445 saw a null source pointer and two zero depths at the division at `0x8C0B9D08`. Both X and Y of the resulting polygon vertex were NaN. A controlled trace with the same parameter counters, input script and cycle target compared the two memory mappings.

| Measurement at the `frames` stop | Unmapped | Two 4 KiB banks |
| --- | ---: | ---: |
| Completed polygon headers | 243,680 | 1,307,668 |
| Completed vertex parameters of all types | 14,115,593 | 24,587,980 |
| Polygon vertex parameters with nonfinite X, Y or Z | 369,506 | 0 |
| Polygon strips ending with fewer than three parameters | 3,350 | 3,822 |
| Frame routine calls | 796 | 796 |

The RAM fix preserves the inputs to the original arithmetic. It does not filter bad coordinates or alter the guest program. The short strips in the corrected run contained two parameters each. A diagnostic grouped them by the return address at submission. There were 3,249 at `0x8C0BA45C`, 472 at `0x8C0CAD04` and 101 at `0x8C0BB3D4`. Whether these strips are intentional remains open. All eight corrected cases had zero nonfinite polygon positions.

## Store-queue survey

For the original counts, check out [251b206](https://github.com/CodaLilitari/OpenDemolition/commit/251b206f532e6ca6969320f5e614c408b10b3c1e) with its matching submodule. Build as in [startup.md](startup.md), then run

```sh
python -B tools/check_startup.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --queues
```

The Windows and Linux traces agree. The table counts 32-byte flushes for each aligned 8 MiB bus window. A single instruction may target several windows. Each row represents a new process starting from boot.

| Case | Distinct instructions | RAM at `0x0C000000` | RAM at `0x0C800000` | Polygon FIFO at `0x10000000` |
| --- | ---: | ---: | ---: | ---: |
| `logos` | 19 | 46 | 4,177,422 | 22,317 |
| `retry` | 28 | 1,528 | 207,266 | 727 |
| `shell` | 46 | 1,437,337 | 1,716,227 | 4,806,646 |
| `select` | 52 | 5,030,003 | 5,309,133 | 5,218,264 |
| `desert` | 58 | 5,031,270 | 5,320,680 | 5,220,986 |
| `frames` | 87 | 5,690,032 | 6,077,793 | 20,242,616 |
| `pause` | 87 | 5,650,783 | 6,039,472 | 20,320,404 |
| `resume` | 87 | 5,654,843 | 6,043,256 | 20,286,178 |

There were no untracked flushes. None of the observed store-queue writes hit the YUV or direct texture ports. Other paths, including channel-2 DMA, can use those ports. In `frames`, 20,242,616 FIFO writes were from the store queues out of 26,124,269 from all sources.

### One four-vertex strip

The `frames` case reached `0x8C04EB00` once, from return address `0x8C050EA6`. The indirect call at `0x8C04EB24` targets `0x8C0C6604` via `0x8C04EC4C`. The callee constructs a header in a destination reached through the first argument. It copies and adjusts command fields starting at offset `0x90` of the second argument. The subsequent helper at `0x8C039FCA` copies in eight-byte units using paired floating-point transfers. Other callers can use this helper for ordinary memory.

A local parameter-type probe combined with `KR_LOG_SQ` found these five submissions. The packet types and end flag are observations at the FIFO, not a claim about what appeared on screen.

| Instruction | Queue | Bus address | Parameter |
| --- | ---: | --- | --- |
| `0x8C04EB56` | 1 | `0x100000E0` | Opaque polygon header |
| `0x8C04EB92` | 0 | `0x10000100` | Vertex |
| `0x8C04EBC0` | 1 | `0x10000120` | Vertex |
| `0x8C04EBEA` | 0 | `0x10000140` | Vertex |
| `0x8C04EC18` | 1 | `0x10000160` | Vertex with end flag |


## After CD audio timing

With [Katana 8418b1f](https://github.com/CodaLilitari/katana-recomp/commit/8418b1f520312ddedc538f9d417731355b8f7229) the same command exercises two different [selection streams](startup.md#cd-audio-and-selection). Both builds still agree, with no untracked queue sites or nonfinite polygon positions. The number of short strips at the selection checkpoint is 3,822 in `select` and 3,942 in `select1`. In `frames` the store queues supplied 20,189,412 of 25,573,968 FIFO writes.

| Case | Distinct instructions | RAM at `0x0C000000` | RAM at `0x0C800000` | Polygon FIFO at `0x10000000` |
| --- | ---: | ---: | ---: | ---: |
| `logos` | 19 | 46 | 4,177,422 | 22,317 |
| `retry` | 28 | 1,528 | 207,266 | 727 |
| `shell` | 46 | 1,434,999 | 1,713,739 | 4,801,410 |
| `select` | 52 | 4,520,639 | 4,799,619 | 5,206,148 |
| `select1` | 52 | 4,743,629 | 5,022,609 | 5,275,298 |
| `desert` | 58 | 4,521,738 | 4,810,886 | 5,208,790 |
| `frames` | 87 | 5,193,572 | 5,580,720 | 20,189,412 |
| `pause` | 87 | 5,139,676 | 5,527,728 | 20,086,789 |
| `resume` | 87 | 5,143,152 | 5,530,944 | 20,062,046 |

## Counting submitted triangles

Rebuild the trace runner with [Katana d931b34](https://github.com/CodaLilitari/katana-recomp/commit/d931b3480e59c6a5dc4db9b44f8bb8f45866d4cc) or a compatible successor. Older builds lack the geometry line that the checker now verifies.

```sh
python -B tools/check_startup.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --suite all --queues
```

The 21 JSON records agreed on Windows and Linux, including every field from the earlier run. Each row below is cumulative from a fresh boot. Counts from different rows should never be added. The case named `frames` runs the Desert update loop.

| Case | Polygon vertices | Strips with at least 3 vertices | Two-vertex strips | Triangle candidates | Zero XY area |
| --- | ---: | ---: | ---: | ---: | ---: |
| `logos` | 6,756 | 1,689 | 0 | 3,378 | 0 |
| `shell` | 5,590,835 | 1,162,521 | 215 | 3,265,363 | 0 |
| `select` | 9,325,861 | 1,848,910 | 3,822 | 5,620,397 | 778 |
| `frames` | 23,904,641 | 5,237,451 | 3,822 | 13,422,095 | 778 |
| `dagobah` | 27,089,684 | 5,930,956 | 4,083 | 15,219,606 | 16,198 |
| `cloudcity` | 28,339,260 | 6,278,274 | 5,730 | 15,771,252 | 1,171 |
| `steer` | 23,371,642 | 5,128,683 | 3,828 | 13,106,620 | 1,840 |

The [checker](../tools/check_startup.py) accounts for each polygon vertex. For example, subtracting two vertices for each of the 5,237,451 long strips and 3,822 short strips in `frames` leaves exactly 13,422,095 candidate triangles. Every short strip across the suite ended at two vertices. There were no interrupted or open strips, pending second blocks or nonfinite triangle positions at any of the 21 stops.

Zero-area candidates are included in the totals. Dagobah recorded the most, even though Cloud City submitted more triangles. This is a useful pair of cases to compare for repeated points and clipping. These counts alone cannot explain the cause or say what appeared on screen. See [Katana's accounting rules](https://github.com/CodaLilitari/katana-recomp/blob/d931b3480e59c6a5dc4db9b44f8bb8f45866d4cc/docs/graphics-trace.md#how-to-reconcile-the-geometry-line).
