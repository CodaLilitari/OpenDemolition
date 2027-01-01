# Screenshots

## In-game Online menu

| Main Menu | Online |
| --- | --- |
| ![Online on the main menu](online-main.png) | ![Host Game, Join Game and Back](online-menu.png) |
| **Host Game** | **Join Game** |
| ![Players, port, delay and rollback](online-host.png) | ![An example address entered](online-join.png) |
| **Waiting for Player 2** | **The router has opened the port** |
| ![The address for friends on the same network, and a button to ask the router](online-waiting.png) | ![The address hidden, with buttons to copy and to show it](online-open.png) |

[Split-screen battle](online-match.png) · [Host Game with PLAYERS](online-players.png), since v0.5.0 · [How to connect](../online.md#in-game-online-menu)

These images show complete 640 × 480 game frames from local US V1.001 builds with [the Online hooks](../../native/online-us-v1.001.csv). The Windows player captured the first two at render requests 700 and 1,180 with `--shot`. The PPM frames were converted to PNG. The Host Game and Join Game pages and the two pages of waiting are from the Linux player on 31 December 2026, cut out of a picture of a virtual display on which two games were played with real keys. The router was one that a test plays, and the addresses are examples: `203.0.113.7`, which it says it has, is kept for documents, and `192.168.1.23` was put into that build in place of the address of the cloud workspace. The page with PLAYERS is from the source of 23 December 2026, on Linux, at render request 900 of such a run. The battle frame shows the Linux player window on an isolated display, from a session that both players started in the game.

The front end at `0x8C069020` uses title index 24 and a last row of 6 for the main list. Its calls to `0x8C0576A0` return at `0x8C06981A` for the title, `0x8C06988C` for unselected rows and `0x8C069936` for the selection. [The hook](../../native/swd_online.c) uses these calls for the new labels, retaining the original fonts, colors and animated background.

## The start window

| [Start window](start.png) | [Enhancements](start-enhancements.png) | [Controls](start-controls.png), since v0.7.0 |
| --- | --- | --- |
| [![Disc image, render scale, picture, display mode, enhancements, game and Play](start.png)](start.png) | [![Ten options and the one-launch 4K preset](start-enhancements.png)](start-enhancements.png) | [![Twelve actions with two keys, the mouse and the gamepad](start-controls.png)](start-controls.png) |

The [start window](../../launcher/start.c) drew these pictures with SDL. The first two show v0.8.0 on Windows with a selection of optional settings enabled. To reproduce the views, run `OpenDemolition --picture FILE.png`, and the same with `enhancements` or `controls` behind it. The disc image is a local US V1.001 CHD. The banner is the [original artwork](../../play/setup-header.png) of the setup below.

## The setup window in v0.6.0

| [First launch](setup.png) | [Build settings](setup-build.png) | [Installed player](setup-player.png) |
| --- | --- | --- |
| [![One-time setup before choosing a disc](setup.png)](setup.png) | [![Where to select the SDL3 folder and the compiler](setup-build.png)](setup-build.png) | [![Player setup with the Play button](setup-player.png)](setup-player.png) |

This is `Setup.pyw`, for those who [build the player themselves](../play.md#one-time-setup). [Its window](../../tools/swd_setup.py) was photographed on Linux on 30 December 2026, at 864 × 702. The first two pictures are a fresh start. For the third the program was told that a player is there. Tk writes with DejaVu Sans on that computer and with Segoe UI on Windows. The banner is [original artwork](../../play/setup-header.png).

## Gameplay

The gameplay pictures on the [README](../../README.md) are frames drawn by OpenDemolition's play build. They show the port working. The game's art in them belongs to its owners (Star Wars: Demolition, Luxoflux and LucasArts, 2000) and is not covered by this repository's licence. The repository holds no retail game data; these are pictures of our build running ([AGENTS.md](../../AGENTS.md#never-commit-game-files)).

| Picture | What it shows | Case | Render request |
| --- | --- | --- | ---: |
| [select-arena.jpg](select-arena.jpg) | Choosing an arena: Tatooine, the Dune Sea | `frames` | 1,600 |
| [choose-contestant.jpg](choose-contestant.jpg) | Choosing a driver and vehicle: Wade Vox, X-34 Landspeeder | `frames` | 2,025 |
| [tatooine.jpg](tatooine.jpg) | Tatooine: driving the Dune Sea, the Swoop targeted | `frames` | 3,602 |
| [hoth.jpg](hoth.jpg) | Hoth: AT-AT walkers | `hoth` | 3,200 |
| [death-star.jpg](death-star.jpg) | The Death Star: a TIE fighter overhead | `deathstar` | 3,300 |
| [naboo.jpg](naboo.jpg) | Naboo: a plaza of statues | `naboo` | 3,150 |
| [yavin4.jpg](yavin4.jpg) | Yavin 4: the temple steps | `yavin4` | 3,300 |
| [cloud-city.jpg](cloud-city.jpg) | Cloud City: an opponent ahead | `cloudcity` | 3,200 |
| [two-players.jpg](two-players.jpg) | Two players on Tatooine: player one waits in the X-34 Landspeeder, player two flies Boba Fett towards the huts | `two-players` | 3,872 |
| [four-players.jpg](four-players.jpg) | Four players on Hoth, among AT-ATs | `four-players` | 3,622 |
| [tatooine-wide.jpg](tatooine-wide.jpg) | The same moment on Tatooine in 16:9 | `frames` | 3,602 |
| [yavin4-wide.jpg](yavin4-wide.jpg) | Yavin 4 in 16:9 | `yavin4` | 3,321 |
| [four-players-wide.jpg](four-players-wide.jpg) | The four players in 16:9 | `four-players` | 3,622 |
| [online-windows.jpg](online-windows.jpg) | The same battle played online: the host's window on Windows, player two in the other window | `check-online2.bat` | 3,872 |
| [online-own-views.jpg](online-own-views.jpg) | One battle on Cloud City played online: what each of the four players sees on their own screen | `four7` | 4,600 |

## How they were made

On 15 December 2026, with [`tools/screenshots.py`](../../tools/screenshots.py):

- **The build.** The baseline play build, Katana's `tools/play.py` with no replacement tables: OpenDemolition ddb468a with Katana 877bd84, GCC 13.3 and SDL 3.4.22 on Linux.
- **The runs.** One per arena. Each plays the startup cases' controller script ([check_startup.py](../../tools/check_startup.py)) into the arena, picked as [arena_checks.py](../../tools/arena_checks.py) picks it. From frame 4,000 it drives: Up held, one swing right and one left, and the laser in pulses. Each picture is the frame drawn for one render request of that run. The run follows virtual time, so the same build and script give the same scene at the same request.
- **The drawing.** OpenGL 4.5 core on Mesa's llvmpipe 25.2, under Xvfb, at the console's own 640 × 480 (`--scale 1`). Another driver draws the same scene with slightly different pixels. [Katana's renderer notes](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#the-gpu-renderer) list how the renderer differs from the console.
- **Why not higher.** When these were made, the menu text picked up a thin line after some letters at `--scale 2`. The lines were sprites less than a pixel wide between letters, which draw nothing at 640 × 480. Katana [68eabec](https://github.com/CodaLilitari/katana-recomp/commit/68eabec) fixed that the same day, so a play build from it draws faithful frames at `--scale 2` too; these pictures are still the 640 × 480 ones.
- **Saved** as JPEG at quality 88 with full colour resolution, by Pillow.

**The two-player picture** was made the same way the same day, from a script of its own (`TWO_PLAYERS` in the tool): a second controller in port B, 2 PLAYER GAMES, Battle Versus on Tatooine and a contestant each, then player two flies, steers and fires while player one waits. It needs Katana 2af2a47, whose controller model answers on ports B to D; the build was the one above with that controller model linked in. The same route was also played as live input, the keyboard for player one and an SDL gamepad for player two ([controls.md](../controls.md#two-players)), and all 31 frames saved from the two runs, this one among them, were the same byte for byte.

**Tatooine, the four players and the three in 16:9** were made the same way on 29 December 2026, with the [native player](../native.md) as it is since [widescreen](../play.md#widescreen), GCC 13.3, SDL 3.4.22 and the same driver. The script of the four players is one of [`tools/port_runs.py`](../../tools/port_runs.py), `together(4, arena=1, seed=640)`: four controllers, MULTI PLAYER GAMES, Hoth, and a contestant for each. Four views come in two halves, the lower one with the second of two render requests, so the picture has to be one with an even number. The wide ones are 854 × 480.

**[One match on four computers](online-own-views.jpg)** is four windows of the native player on one computer, on 30 December 2026: `--aspect 16:9` and `--scale 2`, GCC 13.3, SDL 3.4.22 and the same driver, over a line made 40 to 50 ms long each way (`KR_NET_LAG=40:10`), with rollback. The script is `four7` of [`tools/port_runs.py`](../../tools/port_runs.py), four players on Cloud City. Each window saved what it drew for render request 4,600, player one's is at the top left and player two's beside it, and Pillow put them together at half their size. All four had the same game in all 5,200 frames.

**The online picture** is the frame the host's window drew for render request 3,872 in the fifteenth Windows build's online check (`check-online2.bat`, [online.md](../online.md#what-has-been-checked)) on 15 December 2026: OpenDemolition aa62ebb with Katana d92069d, MinGW, SDL 3.4.22, OpenGL 3.3 on an NVIDIA RTX 5070 Ti (driver 621.47), `--scale 1`. Two play builds on one PC played the two-player route against each other over UDP on 127.0.0.1, player two's controls played back in the second window; the guest's window drew the same frame, byte for byte. Saved as JPEG at quality 88 with full colour resolution, by Pillow, from the host's PPM.

To make them again from your own disc, with a play build from [play.md](../play.md):

```sh
python -B tools/screenshots.py PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN ../dc-work/tracks ../dc-work/screenshots
```

`--around 10` also saves the requests 10 and 20 either side of each, for choosing another moment; `--only NAME` makes one. Keep the output outside the checkout and copy what you keep here, updating this table.
