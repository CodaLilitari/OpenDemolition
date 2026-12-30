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
import shutil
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
    {"name": "test", "description": "Begin one of two fixed tests of the selected build and return at once. "
     "They play by themselves in windows of their own, without sound, and take one to four minutes. "
     "match: two to four players of this build play each other on this computer over a made-up line, and "
     "every frame of their games is compared. speed: one player drives, and the game goes back after every "
     "frame and plays the last ones again, which is what the worst line would ask of this computer. "
     "Read the outcome with result.",
     "inputSchema": params(
         kind={"type": "string", "enum": ["match", "speed"]},
         players={"type": "integer", "minimum": 2, "maximum": 4, "default": 2, "description": "match: how many"},
         delay_ms={"type": "integer", "minimum": 0, "maximum": 300, "default": 40,
                   "description": "match: how long the line is, each way"},
         jitter_ms={"type": "integer", "minimum": 0, "maximum": 100, "default": 10,
                    "description": "match: and how much longer at most"},
         input_delay={"type": "integer", "minimum": 1, "maximum": 10, "default": 2, "description": "match: in frames"},
         rollback={"type": "integer", "minimum": 0, "maximum": 12, "default": 8,
                   "description": "match: at most so many frames ahead of the others, 0 to wait for them"},
         back={"type": "integer", "minimum": 0, "maximum": 12, "default": 5,
               "description": "speed: how many frames it plays again each time"},
         fast={"type": "boolean", "default": False, "description": "match: as fast as it goes, so nothing about the time"})},
    {"name": "result", "description": "What came out of the test, or that it is still going on.",
     "inputSchema": params()},
    {"name": "stop", "description": "Close the player or the test's players and discard temporary files.",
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


KEYS = {8: "Enter", 4: "J", 2: "K", 1024: "U", 512: "I", 16: "W", 32: "S", 64: "A", 128: "D"}


def staged(script, port):
    """What a script (tools/port_runs.py) has for one port, as keys and a gamepad (KR_PLAY_INPUT)"""
    text, held, before, pad = [], 0, (128, 0, 0), False
    for change in script.split(","):
        if (change[0] if change[0].isalpha() else "A") != port:
            continue
        frame, buttons, *more = change.lstrip("ABCD").split(":")
        axes = bytes.fromhex(more[0]) if more else (128, 128, 0, 0)
        now, buttons = (axes[0], axes[2], axes[3]), int(buttons, 16)
        if now != before and not pad:
            text.append(f"{frame}:p+")
            pad = True
        text += [f"{frame}:{'+' if buttons & bit else '-'}{key}" for bit, key in KEYS.items() if (held ^ buttons) & bit]
        if now[0] != before[0]:
            text.append(f"{frame}:a0={max(-32768, min(32767, (now[0] - 128) * 257))}")
        text += [f"{frame}:a{axis}={value * 128}" for axis, value, was in zip((4, 5), now[1:], before[1:]) if value != was]
        held, before = buttons, now
    return ",".join(text)


class Test:
    """Players of this build that play by themselves, in a folder of their own. The numbers are all that can be chosen."""
    SECONDS = 600                               # and no longer, whatever happens
    LOOKS = ("--scale", "--msaa", "--aspect", "--wide", "--fullscreen", "--no-vsync", "--textures", "--no-port")

    def __init__(self, game, disc, kind, numbers):
        import port_runs
        self.game, self.disc, self.kind, self.began = game, disc, kind, time.monotonic()
        self.temp = tempfile.TemporaryDirectory(prefix="swd-test-")
        self.names, self.players, self.numbers = "ABCD"[:numbers["players"] if kind == "match" else 1], [], numbers
        try:
            if kind == "speed":
                # From power-on as fast as it goes, and from the beginning of the match on at its own pace
                script, self.frames = port_runs.one_player(0, seed=700, first=4800, last=7800), 7800
                keys = f"1:+Tab,{staged(script, 'A')},4800:-Tab"
                keys = ",".join(sorted(keys.split(","), key=lambda change: int(change.split(":")[0])))
                self.play("A", keys, *self.looks(), *(["--rollback-check", str(numbers["back"])] if numbers["back"] else []))
                return
            script, self.frames = {2: port_runs.together(2, 0, seed=700, last=6600), 3: port_runs.together(3, seed=701, last=6600),
                                   4: port_runs.together(4, seed=702, last=6600)}[numbers["players"]], 6600
            how = ["--scale", "1", *(["--unthrottled"] if numbers["fast"] else []),
                   *(["--rollback", str(numbers["rollback"])] if numbers["rollback"] else [])]
            self.play("A", staged(script, "A"), *how, "--host", "127.0.0.1:0", "--online-players", str(numbers["players"]),
                      "--input-delay", str(numbers["input_delay"]))
            port = self.host_port()
            for name in self.names[1:]:
                self.play(name, staged(script, name), *how, "--join", f"127.0.0.1:{port}")
        except BaseException:
            self.stop()
            raise

    def looks(self):
        """How the installed game is set to look, from its options.txt"""
        options, chosen = self.game.with_name("options.txt"), []
        lines = options.read_text(encoding="utf-8", errors="replace").splitlines() if options.is_file() else []
        for name, _, value in (line.strip().partition(" ") for line in lines):
            if name in self.LOOKS:
                value = value.strip()
                chosen += [name, str(self.game.parent / value) if name == "--textures" else value] if value else [name]
        return chosen

    def own_copy(self, folder):
        """The program reads its options and writes its log beside itself, so it is not played where it is installed."""
        for library in self.game.parent.glob("*.dll"):
            shutil.copy2(library, folder / library.name)
        return shutil.copy2(self.game, folder / self.game.name)

    def play(self, name, keys, *options):
        folder = Path(self.temp.name) / name
        folder.mkdir()
        exe = self.own_copy(folder)
        shutil.copy2(Path(__file__).resolve().parents[1] / "play/controls.txt", folder / "controls.txt")
        (folder / "options.txt").write_text("--bindings controls.txt\n", encoding="utf-8")
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("KR_", "SWD_"))}
        env.update(KR_PLAY_NO_BOXES="1", KR_PLAY_INPUT=keys, KR_STATE_HASHES=str(folder / "frames.txt"))
        if self.kind == "match" and self.numbers["delay_ms"] + self.numbers["jitter_ms"]:
            env["KR_NET_LAG"] = f"{self.numbers['delay_ms']}:{self.numbers['jitter_ms']}"
        self.players.append(subprocess.Popen(
            [exe, self.disc, "--mute", "--frames", str(self.frames), *options], cwd=folder, env=env, stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)))

    def log(self, name):
        path = Path(self.temp.name) / name / "last-run.log"
        return path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""

    def host_port(self):
        while True:
            over = self.players[0].poll() is not None or time.monotonic() - self.began > 30
            found = re.search(r"on UDP port (\d+)", self.log("A"))
            if found:
                return int(found[1])
            if over:
                raise RuntimeError("the host did not start: " + self.log("A")[-400:])
            time.sleep(0.05)

    def result(self):
        seconds = round(time.monotonic() - self.began)
        out = {"test": self.kind, "seconds": seconds}
        if any(p.poll() is None for p in self.players):
            if seconds < self.SECONDS:
                return {**out, "running": True}
            out["stopped"] = "it took too long"
            for p in self.players:
                p.kill()
        out["running"] = False
        out["exit"] = [p.wait() for p in self.players]
        if self.kind == "match":
            games = []
            for name in self.names:
                path = Path(self.temp.name) / name / "frames.txt"
                games.append(path.read_text().splitlines() if path.is_file() else [])
            shortest = min(map(len, games))
            differ = next((i for i, lines in enumerate(zip(*games)) if len(set(lines)) > 1), None)
            out["frames"] = [len(lines) for lines in games]
            out["the_same_game"] = differ is None and shortest > self.frames - 120      # Whoever is done first ends it for the others.
            if differ is not None:
                out["first_difference_at_frame"] = differ + 1
        said = re.compile(r"katana-recomp: (.*(?:online: |rollback check|held to 60|display|out of step|OpenGL ).*)")
        out["said"] = {name: [line[:400] for line in said.findall(self.log(name))] for name in self.names}
        return out

    def stop(self):
        for p in self.players:
            if p.poll() is None:
                p.kill()
            p.wait()
        self.temp.cleanup()


def numbers_of(args):
    """All of a test's numbers, those that were not given as the tool's description says"""
    spec = next(t["inputSchema"] for t in TOOLS if t["name"] == "test")["properties"]
    if args.get("kind") not in spec["kind"]["enum"]:
        raise ValueError("kind is match or speed")
    numbers = {}
    for name, what in spec.items():
        if name == "kind":
            continue
        value = numbers[name] = args.get(name, what["default"])
        right = type(value) is bool if what["type"] == "boolean" else type(value) is int and what["minimum"] <= value <= what["maximum"]
        if not right:
            raise ValueError(f"{name}: " + ("true or false" if what["type"] == "boolean" else f"{what['minimum']} to {what['maximum']}"))
    return numbers


class Player:
    def __init__(self, game, disc):
        self.game, self.disc = game, disc
        self.proc = self.temp = self.test = None

    def stop(self):
        test, self.test = self.test, None
        if test:
            test.stop()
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
        if name == "result":
            if not self.test:
                raise ValueError("call test first")
            return self.test.result(), None
        if name in ("test", "start") and (self.proc or self.test and self.test.result()["running"]):
            raise ValueError("game already running, call stop first")
        if name == "test":
            numbers = numbers_of(args)
            self.stop()                         # and what is left of the last one
            self.test = Test(self.game, self.disc, args["kind"], numbers)
            return self.test.result(), None
        if name == "start":
            steps = arena_commands(args["arena"]) if "arena" in args else ["state"]
            self.stop()                         # what is left of a test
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
            starting = name == "start" and not (player.proc or player.test)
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
