# Eight arena loads

After [building from local US V1.001 inputs](startup.md), run the arena suite with the new executable. Each case boots separately. No game assets or generated programs belong in the checkout.

```sh
python -B tools/check_startup.py PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks --suite arenas --queues
```

Use `--case cloudcity` to isolate one arena. Use `--suite all` to include the startup, selection and [motion](motion.md) controls. A failed check stops the suite. The last JSON record names the last *successful* case. Check standard error for the failing case.

## Input and evidence

All eight use the `frames` script from [startup.md](startup.md). Insert zero or more ten-frame Left or Right presses starting at frame 1,965, separated by 30 frames from one press start to the next. The [controller mask definitions](https://kos-docs.dreamcast.wiki/controller_8h_source.html) give Left as `0040` and Right as `0080`. The previous and next A presses start at 1,750 and 2,125. The last A at 3,850 leaves the post-load gate. These are timed controller inputs. The scripts never write a level ID.

The filename table starts at `0x8C0E54E8` in the boot image. R4 at `0x8C06C620` matches a pointer from this table, with `PR=0x8C079B48`. The [checker](../tools/arena_checks.py) verifies the selected filename pointer, coverage of every sector of that file, absence of reads from other levels, the [selected bundle sizes](containers.md) and the number of object-handler calls. It also checks the CD audio request. Sector coverage includes programmed I/O and DMA. The JSON field `dma_reads` counts only the latter.

| Case | Additional input | File stem | R4 | First FAD | Sectors | Objects | CD track |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: |
| `frames` | none | DESERT | `0x8C0DA9A8` | 540414 | 1,165 | 78 | 5 |
| `hoth` | Right 1 | HOTH | `0x8C0DA998` | 537778 | 1,247 | 74 | 6 |
| `naboo` | Right 2 | NABOO | `0x8C0DA984` | 535194 | 1,296 | 165 | 7 |
| `deathstar` | Right 3 | DETHSTAR | `0x8C0DA970` | 539025 | 1,389 | 124 | 8 |
| `dagobah` | Right 4 | DAGOBAH | `0x8C0DA95C` | 541579 | 1,033 | 69 | 9 |
| `moseisley` | Right 5 | MOSEISLY | `0x8C0DA948` | 536490 | 1,288 | 166 | 10 |
| `yavin4` | Left 2 | YAVIN4 | `0x8C0DA934` | 534315 | 879 | 78 | 11 |
| `cloudcity` | Left 1 | CLOUDCTY | `0x8C0DA920` | 542612 | 1,158 | 144 | 12 |

## What ran after loading

The original measurements with [Katana 6888cf7](https://github.com/CodaLilitari/katana-recomp/commit/6888cf75c96f0041729e7e839279278fe6e9e72b) are from virtual frame 4,650, with a target of 15.5 billion cycles per process. The counts are entries at `0x8C04EE40`, `0x8C078900` and `0x8C075E40`. A pair test records a comparison, regardless of its outcome. The last column counts [short polygon strips](graphics.md) from boot onward.

| Case | Frame calls | Object passes | Pair tests on Windows | Pair tests on Linux | Short strips |
| --- | ---: | ---: | ---: | ---: | ---: |
| `frames` | 793 | 793 | 140,248 | 140,248 | 3,822 |
| `hoth` | 798 | 798 | 168,156 | 168,156 | 3,905 |
| `naboo` | 797 | 797 | 279,416 | 279,416 | 3,822 |
| `deathstar` | 795 | 795 | 131,027 | 131,027 | 3,825 |
| `dagobah` | 796 | 796 | 98,561 | 98,561 | 4,083 |
| `moseisley` | 799 | 799 | 117,409 | 117,412 | 3,841 |
| `yavin4` | 798 | 798 | 186,538 | 186,538 | 3,822 |
| `cloudcity` | 759 | 789 | 91,406 | 91,406 | 5,799 |

Cloud City has 30 more object passes than frame calls. The pass at `0x8C04EFA0` returns to `0x8C04EFA4` inside a loop. The test at `0x8C04F012`–`0x8C04F018` compares the loop counter with a word at `0x8C1B6FEC` and branches back to `0x8C04EF60`. A one-to-one correspondence is therefore a measurement for specific inputs, not a general invariant.

Windows Clang 20 and Linux GCC 15 passed all eight checks. The same inputs reproduced two differences on repeated runs. Hoth stopped at cycles 15,500,004,819 and 15,500,004,823 respectively. Mos Eisley stopped at 15,500,004,817 and 15,500,004,819. In Mos Eisley the Linux run also recorded three more pair tests, one additional strip, four more vertices and four more polygon FIFO blocks. The first and last return addresses and the loader observations agree. See the [cross-platform retest](#cross-platform-retest) for the result after changing FSCA. All eight runs on both platforms recorded zero nonfinite polygon positions. These traces establish loader and update activity. They do not establish visible or playable arenas.

## Three selection controls

Run these with `--case` or include them with `--suite all`. The base case is Desert. Only the indicated input changes. Each control still reaches 78 object records. The bundle list uses one-based indices from the [COMMON container](containers.md).

| Case | Change to the base script | Stream | Callbacks | Common mask | Bundles | Unique COMMON sectors |
| --- | --- | --- | ---: | --- | --- | ---: |
| `frames` | none | WVSH004 | 15 | `80000157` | 1, 2, 3, 5, 7, 9 | 2,432 |
| `frames1` | move the A press at 2,875 to 2,905 | WVSH001 | 15 | `80000157` | 1, 2, 3, 5, 7, 9 | 2,432 |
| `right2450` | Right at 2,450–2,459 | BFSH004 | 18 | `8000015D` | 1, 3, 4, 5, 7, 9 | 2,432 |
| `right2700` | Right at 2,700–2,709 | WVSH004 | 15 | `80000257` | 1, 2, 3, 5, 7, 10 | 2,624 |

The two WVSH streams differ in their early reads. At 10.5 billion cycles, `select` had covered 1,168 COMMON sectors and `select1` had covered 688. By the longer checkpoint the two scripts select identical bundles and cover the same 2,432 sectors. In contrast, `right2450` changes the second selected bundle without changing the eventual sector count. The file and trace checks can distinguish these outcomes without guessing a character name or menu label.

## Cross-platform retest

![Eight successful headless level checks. Each row compares counts for object records, frame calls, object passes and pair tests. The tables on this page give the values.](images/arena-checks.png)

The report combines the object counts in [Input and evidence](#input-and-evidence) with the retest below. Desert uses `frames`. The separate `desert` case stops at the confirmation gate. Frame calls count entries to the update routine. A pair test records a comparison even if the objects never collide.

With [Katana 053383d](https://github.com/CodaLilitari/katana-recomp/commit/053383d1996b8b2882cc6fcf7f93b7f1c9f26555), Windows Clang 20 and Linux GCC 15 produced identical JSON summaries for all 21 cases in `--suite all --queues`. We kept the same generated game code and changed only the runtime core in each build. The [FSCA implementation](https://github.com/CodaLilitari/katana-recomp/blob/053383d1996b8b2882cc6fcf7f93b7f1c9f26555/docs/fsca.md) now computes sine and cosine consistently under truncation. The earlier version returned different float pairs for 107 of 65,536 phases in a separate sweep.

| Case | Stop cycle | Frame calls | Object passes | Pair tests | Short strips |
| --- | ---: | ---: | ---: | ---: | ---: |
| `frames` | 15,500,004,815 | 793 | 793 | 140,248 | 3,822 |
| `hoth` | 15,500,004,813 | 798 | 798 | 168,156 | 3,905 |
| `naboo` | 15,500,004,823 | 797 | 797 | 279,416 | 3,822 |
| `deathstar` | 15,500,004,829 | 795 | 795 | 131,027 | 3,825 |
| `dagobah` | 15,500,004,827 | 796 | 796 | 98,561 | 4,083 |
| `moseisley` | 15,500,004,813 | 799 | 799 | 117,457 | 3,841 |
| `yavin4` | 15,500,004,884 | 798 | 798 | 186,538 | 3,822 |
| `cloudcity` | 15,500,005,403 | 759 | 789 | 91,472 | 5,730 |

The two builds now agree on the Hoth and Mos Eisley stops, the Mos Eisley comparison count and the [steering run](motion.md). The change also affected some counts that previously agreed across builds, including Cloud City pair tests. Matching summaries do not establish the exact arithmetic or timing of the console.

**After the effects change of 14 December** ([Katana ca86a98](https://github.com/CodaLilitari/katana-recomp/commit/ca86a98), Linux GCC 13.3, one platform so far) the same runs give:

| Case | Stop cycle | Frame calls | Object passes | Pair tests | Short strips |
| --- | ---: | ---: | ---: | ---: | ---: |
| `frames` | 15,500,004,821 | 793 | 793 | 140,246 | 3,822 |
| `hoth` | 15,500,004,830 | 798 | 798 | 168,184 | 3,905 |
| `naboo` | 15,500,004,808 | 797 | 797 | 279,416 | 3,822 |
| `deathstar` | 15,500,004,828 | 795 | 795 | 131,025 | 3,825 |
| `dagobah` | 15,500,004,818 | 796 | 796 | 98,544 | 4,083 |
| `moseisley` | 15,500,004,815 | 799 | 799 | 117,462 | 3,841 |
| `yavin4` | 15,500,004,872 | 798 | 798 | 186,539 | 3,822 |
| `cloudcity` | 15,500,005,404 | 768 | 789 | 93,248 | 5,614 |

Seven arenas keep their frame calls and object passes, and their pair tests move by 28 at most. Cloud City gains nine frame calls. The game now hears its effects end, retires their voices and does different work in its sound interrupt, which is enough to move when things happen by a few cycles; [the reference note](startup.md#the-references-changed-on-14-december-2026) has the rest.
