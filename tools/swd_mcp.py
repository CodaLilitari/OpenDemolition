#!/usr/bin/env python3
"""Offline OpenDemolition MCP server over standard input and output.

Use the configured installation or supply both --game PLAYER and --disc IMAGE.
Adapted from OpenMKGold's tools/mkg_mcp.py for Katana's --agent-stdio driver.
SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

import argparse
import base64
from concurrent.futures import ThreadPoolExecutor, TimeoutError as ReplyTimeout
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import time
import zlib

VERSIONS = ("2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05")
TIMEOUT = 120
LIMIT = 7200
BUTTONS = {
    "up": 16, "down": 32, "left": 64, "right": 128, "start": 8, "pause": 8,
    "a": 4, "accelerate": 4, "select": 4, "b": 2, "target": 2,
    "x": 1024, "brake": 1024, "y": 512, "look_back": 512,
    "left_trigger": 65536, "weapon": 65536, "right_trigger": 131072, "laser": 131072,
}


def params(**properties):
    return {"type": "object", "properties": properties, "additionalProperties": False}


PAD = {"type": "array", "items": {"type": "string", "enum": list(BUTTONS)},
       "description": "Buttons held together. Omit or pass [] for neutral."}
HOLD = params(frames={"type": "integer", "minimum": 1, "maximum": LIMIT, "default": 1},
              p1=PAD, p2=PAD)
ARENAS = ("tatooine", "hoth", "naboo", "deathstar", "dagobah", "moseisley", "yavin4", "cloudcity")
TOOLS = [
    {"name": "start", "description": "Start an isolated game at frame 1. Optional arena replays the "
     "baseline menu inputs to frame 4510. Check the result with screenshot.",
     "inputSchema": params(arena={"type": "string", "enum": list(ARENAS)})},
    {"name": "state", "description": "Read frame and render counts without advancing.",
     "inputSchema": params()},
    {"name": "step", "description": "Advance a hold or sequence of holds up to 7200 frames total. "
     "Steer with left/right. A or up accelerates, X or down brakes, B targets, Y looks back. "
     "Right trigger fires the laser, left trigger fires the pickup. Start or A advances menus. "
     "Start pauses. Release with a neutral hold between taps. Both analog sticks stay centered.",
     "inputSchema": params(**HOLD["properties"], sequence={"type": "array", "items": HOLD,
                                                           "minItems": 1, "maxItems": 128})},
    {"name": "screenshot", "description": "Read the current frame as a PNG and return its state.",
     "inputSchema": params()},
    {"name": "stop", "description": "Close the player and discard temporary files.",
     "inputSchema": params()},
]


def mask(buttons):
    if not isinstance(buttons, list):
        raise ValueError("p1 and p2 must be arrays of button names")
    bits = 0
    for button in buttons:
        if not isinstance(button, str) or button not in BUTTONS:
            raise ValueError(f"unknown button {button!r}")
        bits |= BUTTONS[button]
    return bits


def commands(args):
    """Validate all holds before sending any input to the player."""
    holds = args.get("sequence", [args])
    if "sequence" in args and len(args) != 1:
        raise ValueError("use a sequence or a single hold")
    if not isinstance(holds, list) or not 1 <= len(holds) <= 128:
        raise ValueError("expected 1–128 holds")
    total = 0
    result = []
    for hold in holds:
        if not isinstance(hold, dict) or hold.keys() - HOLD["properties"].keys():
            raise ValueError("a hold accepts only frames, p1 and p2")
        n = hold.get("frames", 1)
        if type(n) is not int or n < 1 or total + n > LIMIT:
            raise ValueError("expected 1–7200 total frames")
        total += n
        result.append(f"step {n} {mask(hold.get('p1', []))} {mask(hold.get('p2', []))}")
    return result


def arena_commands(arena):
    """Convert the reference case's absolute frame numbers to Katana holds."""
    if arena not in ARENAS:
        raise ValueError("unknown arena")
    import check_startup
    case = "frames" if arena == "tatooine" else arena
    events = check_startup.CASES[case][1].split(",")
    frame, mask_p1 = 1, 0
    steps = ["state"]
    for event in [*events, "4510:0000"]:
        at, buttons = event.split(":")
        steps.append(f"step {int(at) - frame} {mask_p1} 0")
        frame, mask_p1 = int(at), int(buttons, 16)
    return steps


def ppm_png(ppm):
    """Encode the player's P6 screenshot without changing scanline order."""
    def chunk(kind, data):
        return (struct.pack(">I", len(data)) + kind + data +
                struct.pack(">I", zlib.crc32(kind + data)))

    header = re.match(rb"P6\s+(\d{1,4})\s+(\d{1,4})\s+255(?:\r\n|\s)", ppm)
    if not header:
        raise ValueError("expected a binary P6 screenshot")
    w, h = map(int, header.groups())
    rgb = ppm[header.end():]
    if not (0 < w <= 4096 and 0 < h <= 4096 and len(rgb) == 3*w*h):
        raise ValueError("bad screenshot dimensions or pixel count")
    rows = b"".join(b"\0" + rgb[i:i + 3*w] for i in range(0, len(rgb), 3*w))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 3)) + chunk(b"IEND", b""))


class Player:
    def __init__(self, game, disc):
        self.game, self.disc = game, disc
        self.proc = self.temp = None

    def stop(self):
        proc, self.proc = self.proc, None
        try:
            if proc:
                with proc:
                    if proc.poll() is None:
                        try:
                            proc.stdin.write(b"quit\n")
                            proc.stdin.close()
                            proc.wait(timeout=2)
                        except (OSError, subprocess.TimeoutExpired):
                            proc.kill()
        finally:
            if self.temp:
                self.temp.cleanup()
                self.temp = None

    def exchange(self, steps):
        # Read pipes in a worker so a stalled player can be stopped on Windows too.
        deadline = time.monotonic() + TIMEOUT
        with ThreadPoolExecutor(max_workers=1) as reader:
            for command in steps:
                self.proc.stdin.write((command + "\n").encode("ascii"))
                self.proc.stdin.flush()
                pending = reader.submit(self.proc.stdout.readline, 65536)
                try:
                    line = pending.result(timeout=deadline - time.monotonic())
                except ReplyTimeout:
                    self.proc.kill()
                    raise RuntimeError("player timed out") from None
                if not line.endswith(b"\n"):
                    raise RuntimeError("player closed the agent pipe or sent an oversized reply")
                try:
                    state = json.loads(line)
                except ValueError as exc:
                    raise RuntimeError("invalid player reply") from exc
                if not isinstance(state, dict):
                    raise RuntimeError("invalid player reply")
                if "error" in state:
                    raise ValueError(str(state["error"]))
                if any(type(state.get(k)) is not int for k in ("frame", "renders")):
                    raise RuntimeError("missing player counters")
        return state

    def call(self, name, args):
        spec = next(t["inputSchema"] for t in TOOLS if t["name"] == name)
        if not isinstance(args, dict) or args.keys() - spec["properties"].keys():
            raise ValueError("unexpected tool arguments")
        if name == "stop":
            self.stop()
            return {"stopped": True}, None
        if name == "start":
            if self.proc:
                raise ValueError("game already running, call stop first")
            steps = arena_commands(args["arena"]) if "arena" in args else ["state"]
            self.temp = tempfile.TemporaryDirectory(prefix="swd-offline-")
            env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("KR_", "SWD_"))}
            self.proc = subprocess.Popen(
                [self.game, self.disc, "--agent-stdio", "--mute", "--unthrottled", "--no-vsync",
                 "--scale", "1"], cwd=self.temp.name, env=env, stdin=subprocess.PIPE,
                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            return self.exchange(steps), None
        if not self.proc:
            raise ValueError("call start first")
        if name == "screenshot":
            path = Path(self.temp.name) / "frame.ppm"
            path.unlink(missing_ok=True)
            state = self.exchange(["shot"])
            return state, ppm_png(path.read_bytes())
        return self.exchange(commands(args) if name == "step" else ["state"]), None


def dispatch(player, msg):
    if not isinstance(msg, dict) or msg.get("jsonrpc") != "2.0" or not isinstance(msg.get("method"), str):
        return {"id": None, "error": {"code": -32600, "message": "invalid request"}}
    if "id" not in msg:
        return None  # Notifications never control the game.
    method, p = msg["method"], msg.get("params", {})
    out = {"id": msg["id"]}
    if not isinstance(p, dict):
        out["error"] = {"code": -32602, "message": "invalid params"}
    elif method == "initialize":
        v = p.get("protocolVersion")
        out["result"] = {"protocolVersion": v if v in VERSIONS else VERSIONS[0],
                         "capabilities": {"tools": {}},
                         "serverInfo": {"name": "opendemolition", "version": "1.0"}}
    elif method == "ping":
        out["result"] = {}
    elif method == "tools/list":
        out["result"] = {"tools": TOOLS}
    elif method == "tools/call":
        name = p.get("name")
        if name not in [t["name"] for t in TOOLS]:
            out["error"] = {"code": -32602, "message": "unknown tool"}
        else:
            starting = name == "start" and player.proc is None
            try:
                state, png = player.call(name, p.get("arguments", {}))
                content = [{"type": "text", "text": json.dumps(state)}]
                if png:
                    content.append({"type": "image", "mimeType": "image/png",
                                    "data": base64.b64encode(png).decode("ascii")})
                out["result"] = {"content": content}
            except (ValueError, RuntimeError, OSError) as exc:
                if starting or not isinstance(exc, ValueError):
                    player.stop()
                out["result"] = {"isError": True, "content": [{"type": "text", "text": str(exc)}]}
    else:
        out["error"] = {"code": -32601, "message": "method not found"}
    return out


def serve(player):
    try:
        for line in sys.stdin.buffer:
            try:
                msg = json.loads(line)
            except ValueError:
                reply = {"id": None, "error": {"code": -32700, "message": "parse error"}}
            else:
                reply = dispatch(player, msg)
            if reply:
                print(json.dumps({"jsonrpc": "2.0", **reply}), flush=True)
    finally:
        player.stop()


def paths(game, disc):
    if game is None and disc is None:
        import swd_install
        import swd_setup
        folder, _, _ = swd_setup.settings(swd_setup.data_dir())
        game = swd_install.player_path(folder)
        disc = Path((folder / "disc.txt").read_text(encoding="utf-8").rstrip("\r\n"))
        if not disc.is_absolute():
            raise ValueError("run OpenDemolition setup to select a local disc")
    if game is None or disc is None or not game.is_file() or not disc.exists():
        raise ValueError("run setup first or provide both --game PLAYER and --disc IMAGE")
    return game.resolve(), disc.resolve()


if __name__ == "__main__":
    # Keep sibling setup modules available under python -I.
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument("--game", type=Path)
    cli.add_argument("--disc", type=Path)
    cfg = cli.parse_args()
    try:
        player = Player(*paths(cfg.game, cfg.disc))
    except (OSError, ValueError) as error:
        cli.error(str(error))
    serve(player)
