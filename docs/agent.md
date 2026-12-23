# Offline agent controls

[Set up the game](play.md#one-time-setup) once with your own US V1.001 image. The [MCP server](../tools/swd_mcp.py) starts a separate, hidden player. It needs a working OpenGL display even when hidden. A normal launch never starts the server.

## Connect an MCP client

Register a **stdio** server with your client. Replace the script path with its absolute path on your machine. Use a Python 3.10+ executable such as `python3` on Linux. No extra Python packages are required.

```json
{
  "mcpServers": {
    "opendemolition": {
      "command": "python",
      "args": ["-I", "-B", "C:/Games/OpenDemolition/tools/swd_mcp.py"]
    }
  }
}
```

With no other arguments the server reads setup's selected player and its `disc.txt` at startup. Restart the server after an update. Alternatively supply **both** paths to a compatible build and your image.

```sh
python -I -B tools/swd_mcp.py --game "/path/to/OpenDemolition" --disc "/path/to/game.chd"
```

Use a player built with this project's [Katana version](https://github.com/CodaLilitari/katana-recomp/commit/b5047eaa88b27c0a8d1f27ee75d96c2c8ebed8f9) or a compatible newer build. The toolkit in the v0.1.0 source archive lacks this protocol.

## Try a drive on Hoth

In an MCP client, ask the agent to start on Hoth, take a screenshot, accelerate and steer right while firing the laser for 60 frames, then capture another screenshot and stop. The corresponding tool calls are below.

| Tool | Arguments | Result |
| --- | --- | --- |
| `start` | `{"arena":"hoth"}` | Launch a fresh session and replay controller inputs to frame 4510. Pass `{}` to stop at frame 1 instead. |
| `screenshot` | `{}` | Read the most recent rendered frame as a 640 × 480 PNG. Wait for a render first. |
| `step` | `{"frames":60,"p1":["accelerate","right","laser"]}` | Hold the three controls together for one second of game time. |
| `state` | `{}` | Read the virtual frame and render count without advancing. |
| `screenshot` | `{}` | Capture the result at frame 4570. |
| `stop` | `{}` | Close the player and discard the temporary files. |

The arena names are `tatooine`, `hoth`, `naboo`, `deathstar`, `dagobah`, `moseisley`, `yavin4` and `cloudcity`. They replay the [baseline cases](../tools/check_startup.py) and [arena choices](../tools/arena_checks.py) through the menus. Timings may differ on a custom build. Verify the scene with a screenshot. The `game` field is reserved and currently empty. The driver reports no inferred health, position or score.

`step` accepts `p1` and `p2` arrays. Omit either for neutral. Use `up`, `down`, `left`, `right`, `start`, `a`, `b`, `x`, `y`, `left_trigger` or `right_trigger`. The [game controls](../play/controls.txt) also have aliases `accelerate`, `brake`, `target`, `look_back`, `weapon`, `laser`, `pause` and `select`. Sticks stay centered and triggers are fully pressed or released. For multiple holds, pass one sequence of up to 128 holds totaling up to 7,200 frames. A neutral interval releases the buttons between taps.

```json
{"sequence":[{"frames":6,"p1":["start"]},{"frames":24},{"frames":6,"p1":["a"]}]}
```

## Two fixed tests

`test` begins one of two tests of the selected build and answers at once. `result` says how it stands or what came out of it, and `stop` ends it. They play by themselves for one to four minutes, in windows that everybody can see. The numbers below are all that can be chosen: there is no way to run anything else with them.

| `kind` | What it does | What can be set |
| --- | --- | --- |
| `match` | Two to four players of this build play each other on this computer, over a made-up line. Every frame of their games is compared. | `players`, the line's `delay_ms` and `jitter_ms`, `input_delay` and `rollback` in frames, and `fast` to play without keeping time |
| `speed` | One player drives, and the game goes back `back` frames after each one and plays them again. The worst line would ask that of this computer ([what it means](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/online.md#is-this-pc-quick-enough)). It looks as the installed game is set to look. | `back` |

`{"kind":"match","delay_ms":60,"jitter_ms":10}` answers with `the_same_game`, or the first frame at which two games differ. `said` has what each player's log says about the match, late pictures and the display.

The players are copies in a temporary folder, with the installed one's settings for `speed`. The installed game, its log and its saves are not touched.

## Isolation and direct access

The adapter does not attach to an existing session, and only a `match` listens for others, on 127.0.0.1. `start` begins one muted player with an explicit disc, temporary working directory and no inherited `KR_*` or `SWD_*` variables. Katana skips `options.txt`, ordinary controller input and the normal player log in agent mode. VMUs and netplay are disabled. Screenshots go to the connected client. Disconnecting closes the child and removes its working directory.

For a direct harness, use [Katana's stdio driver](https://github.com/CodaLilitari/katana-recomp/blob/b5047eaa88b27c0a8d1f27ee75d96c2c8ebed8f9/docs/play.md) in a fresh, disposable working directory. Clear `KR_*` and `SWD_*` first, especially `KR_MAPLE_MEMORY` and `KR_STATE_HASHES`. Pass absolute paths.

```sh
/path/to/OpenDemolition /path/to/game.chd --agent-stdio --mute --unthrottled --no-vsync --scale 1
```

Send one line at a time. `state` gets the initial JSON reply. `step 240 0 0` advances 240 frames with neutral pads. `shot` writes `frame.ppm` there and returns state. `quit` exits. Prefer the adapter for named inputs, PNG output, timeout handling and automatic cleanup.

## Verified behavior

On 19 December 2026 a Windows x64 player built by the launcher with Katana b5047ea reached all eight arenas using `start` presets. Each screenshot was checked at frame 4510. A second Tatooine screenshot followed 60 frames of acceleration, steering and laser input. On Linux under Xvfb, the explicit Tatooine input sequence reached the same frame and render counts as Windows (3,644 renders at frame 4510 and 3,704 at frame 4570). Both tests checked installed file sizes and modification times before and after, and detected no writes to the test VMU or trace paths supplied through the environment.

[Automated tests](../tests/test_swd_mcp.py) use a synthetic player. Run them without game data using `python -B -m unittest discover -s tests -p test_swd_mcp.py`.
