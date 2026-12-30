"""Exercise the offline MCP adapter with a synthetic player and no game data."""

import base64
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch
import zlib

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import swd_mcp as mcp  # noqa: E402
import swd_setup as setup  # noqa: E402


# Python is the configured player and its script stands in for the disc.
CHILD = r'''
import json, os, sys
from pathlib import Path
assert Path(sys.argv[0]).is_absolute()
assert sys.argv[1:] == ["--agent-stdio", "--mute", "--unthrottled", "--no-vsync", "--scale", "1"]
assert not any(k.upper().startswith(("KR_", "SWD_")) for k in os.environ)
assert not list(Path.cwd().iterdir())
print("private diagnostics", file=sys.stderr, flush=True)
frame, inputs = 1, []
for index, line in enumerate(sys.stdin):
    cmd = line.strip()
    if not index:
        assert cmd == "state"
    if cmd == "quit":
        break
    if cmd.startswith("step "):
        n, a, b = map(int, cmd.split()[1:])
        frame += n
        inputs.append([n, a, b])
    elif cmd == "shot":
        Path("frame.ppm").write_bytes(b"P6\n2 1\n255\n\n \0\xff \x90")
    else:
        assert cmd == "state"
    print(json.dumps(dict(frame=frame, renders=frame-1, game=dict(cwd=os.getcwd(), inputs=inputs))), flush=True)
'''


# And one for the tests it can begin: it writes down what it was started with, and a game that goes wrong for B if there is a
# file that says so.
PLAYER = r'''
import json, os, sys, time
from pathlib import Path
here, args = Path.cwd(), sys.argv[1:]
with open("last-run.log", "w") as log:
    print("katana-recomp: disc with 15 tracks\nkatana-recomp: OpenGL 9.9 made up", file=log)
    if "--host" in args:
        print("katana-recomp: online: hosting 2 players on UDP port 40123", file=log)
    known = {k: v for k, v in os.environ.items() if k.upper().startswith(("KR_", "SWD_"))}
    given = dict(args=args, env=known, files=sorted(p.name for p in here.iterdir()))
    Path(__file__).with_name(here.name + ".json").write_text(json.dumps(given))
    print("katana-recomp: held to 60 frames a second: 3 of 9 frames came more than 4 ms late", file=log)
wrong = Path(__file__).with_name("wrong").is_file() and here.name == "B"
if Path(__file__).with_name("never ends").is_file():
    time.sleep(60)
with open(os.environ["KR_STATE_HASHES"], "w") as out:
    for i in range(1, int(args[args.index("--frames") + 1]) + 1):
        print(i, i * 7, "other" if wrong and i > 100 else "same", file=out)
'''


def call(name, **args):
    return {"method": "tools/call", "params": {"name": name, "arguments": args}}


def rpc(i, request):
    return {"jsonrpc": "2.0", "id": i, **request}


class Agent(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home = Path(temp.name).resolve()
        self.stub = self.home / "sample disc.py"
        self.stub.write_text(CHILD, encoding="utf-8")

    def run_server(self, requests):
        messages = [rpc(i, req) for i, req in enumerate(requests)]
        notification = {"jsonrpc": "2.0", **call("start")}
        stdin = "".join(json.dumps(m) + "\n" for m in [notification, *messages])
        env = dict(os.environ, KR_MAPLE_MEMORY="saves", KR_STATE_HASHES="hashes",
                   SWD_FRESH_INPUT="1", KR_MAPLE_SCRIPT="script")
        proc = subprocess.run([sys.executable, "-I", "-B", TOOLS / "swd_mcp.py",
                               "--game", sys.executable, "--disc", self.stub.name],
                              input=stdin, text=True, capture_output=True, env=env, cwd=self.home,
                              check=True, timeout=15)
        replies = [json.loads(line) for line in proc.stdout.splitlines()]
        self.assertEqual([r["id"] for r in replies], list(range(len(requests))))
        self.assertEqual(list(self.home.iterdir()), [self.stub])
        return [r.get("result", r.get("error")) for r in replies]

    def test_arena_start(self):
        import arena_checks
        self.assertEqual(set(mcp.ARENAS) - {"tatooine"}, set(arena_checks.ARENAS) - {"frames"})
        for arena in mcp.ARENAS:
            steps = mcp.arena_commands(arena)
            counts = [int(cmd.split()[1]) for cmd in steps[1:]]
            self.assertTrue(all(n > 0 for n in counts))
            self.assertEqual(1 + sum(counts), 4510)
        bad, good, stop = self.run_server([call("start", arena="other"), call("start", arena="hoth"),
                                             call("stop")])
        self.assertTrue(bad["isError"])
        s = json.loads(good["content"][0]["text"])
        self.assertEqual(s["frame"], 4510)
        self.assertIn([10, 128, 0], s["game"]["inputs"])
        self.assertNotIn("isError", stop)

    def test_transport_and_both_pads(self):
        seq = [{"frames": 12, "p1": ["start"], "p2": ["select"]}, {},
               {"frames": 24, "p1": ["left", "accelerate", "laser", "target"],
                "p2": ["right", "brake", "weapon", "look_back"]}]
        replies = self.run_server([
            {"method": "initialize", "params": {"protocolVersion": "2025-06-18"}},
            {"method": "tools/list"}, call("start"), call("step", sequence=seq), call("state"),
            call("screenshot"), call("stop"), call("start")])
        self.assertEqual(replies[0]["protocolVersion"], "2025-06-18")
        self.assertEqual([t["name"] for t in replies[1]["tools"]],
                         ["start", "state", "step", "screenshot", "test", "result", "stop"])
        states = [json.loads(r["content"][0]["text"]) for r in replies[2:]]
        self.assertEqual(states[0]["frame"], 1)
        self.assertEqual(states[1]["frame"], 38)
        self.assertEqual(states[1]["game"]["inputs"],
                         [[12, 8, 4], [1, 0, 0], [24, 64+4+131072+2, 128+1024+65536+512]])
        self.assertEqual(states[1], states[2])
        self.assertEqual(states[2], states[3])
        image = replies[5]["content"][1]
        self.assertEqual(image["mimeType"], "image/png")
        data = base64.b64decode(image["data"], validate=True)
        self.assertTrue(data.startswith(b"\x89PNG\r\n\x1a\n"))
        self.assertEqual(zlib.decompress(data[41:]), b"\0\n \0\xff \x90")
        self.assertTrue(states[4]["stopped"])
        self.assertNotEqual(states[0]["game"]["cwd"], states[5]["game"]["cwd"])
        for state in (states[0], states[5]):  # stop and EOF
            self.assertFalse(Path(state["game"]["cwd"]).exists())

    def test_invalid_input_never_advances(self):
        bad = [call("start", preset="title"), call("start", game="other"), call("step"),
               call("start"), call("screenshot", path="other"), call("step", p2=["block"]),
               call("step", p1="left"), call("step", sequence=[]),
               call("step", sequence=[{}, {"p1": ["quit"]}]),
               call("step", sequence=[{}, {"frames": 7200}]),
               call("step", sequence=[{}], frames=1), call("step", sequence=[{}] * 129)]
        bad.extend(call("step", frames=v) for v in (True, -1, 0, 7201, 1.5, "2"))
        replies = self.run_server([*bad[:3], call("start"), *bad[3:], call("state"), call("unknown")])
        for i, reply in enumerate(replies[:-2]):
            if i != 3:
                self.assertTrue(reply["isError"])
        self.assertEqual(json.loads(replies[-2]["content"][0]["text"])["frame"], 1)
        self.assertEqual(replies[-1]["code"], -32602)

    def test_configured_player(self):
        folder = self.home / "My game"
        folder.mkdir()
        (self.home / "launcher.json").write_text(json.dumps({"folder": str(folder)}), encoding="utf-8")
        exe = setup.installer.player_path(folder)
        exe.touch()
        (folder / "disc.txt").write_text(str(self.stub) + "\n", encoding="utf-8")
        with patch.object(setup, "data_dir", return_value=self.home):
            self.assertEqual(mcp.paths(None, None), (exe, self.stub))
            for pair in ((None, self.stub), (exe, None)):
                with self.assertRaises(ValueError):
                    mcp.paths(*pair)
            (folder / "disc.txt").write_text("", encoding="utf-8")
            with self.assertRaises(ValueError):
                mcp.paths(None, None)

    def test_start_failure_and_stall_cleanup(self):
        for body in ("pass", "input(); print('garbage')", "input(); print('{}')",
                     "input(); print('{\"error\":\"no image\"}')", "import time; time.sleep(10)"):
            self.stub.write_text(body, encoding="utf-8")
            player = mcp.Player(sys.executable, self.stub)
            with self.subTest(body=body), patch.object(mcp, "TIMEOUT", 0.5):
                reply = mcp.dispatch(player, rpc(1, call("start")))
                self.assertTrue(reply["result"]["isError"])
                self.assertIsNone(player.proc)
                self.assertIsNone(player.temp)

    def test_script_as_keys(self):
        script = "B5:0000,90:0008,96:0000,B2700:0004,B2706:0010:ff80ff00,B2800:0010:80800000,300:0030,310:0020"
        self.assertEqual(mcp.staged(script, "A"), "90:+Enter,96:-Enter,300:+W,300:+S,310:-W")
        self.assertEqual(mcp.staged(script, "B"), "2700:+J,2706:p+,2706:-J,2706:+W,2706:a0=32639,2706:a4=32640,2800:a0=0,2800:a4=0")
        self.assertEqual(mcp.staged(script, "C"), "")

    def begin(self, **args):
        """The server's answer to `test`, and a way to ask for the rest"""
        self.stub.write_text(PLAYER, encoding="utf-8")
        game = self.home / "game"
        game.touch()
        player = self.player = mcp.Player(game, self.stub)
        self.addCleanup(player.stop)

        def ask(name, **more):
            out = mcp.dispatch(player, rpc(1, call(name, **more)))["result"]
            text = out["content"][0]["text"]
            return text if out.get("isError") else json.loads(text)

        def outcome():
            for _ in range(600):
                told = ask("result")
                if not told["running"]:
                    return told
                time.sleep(0.05)
            self.fail("it does not end")
        with patch.object(mcp.Test, "own_copy", return_value=sys.executable):
            told = ask("test", **args)
        return told, ask, outcome

    def started_with(self, name):
        """What the player says that it was given: its arguments, variables and files"""
        given = json.loads((self.home / (name + ".json")).read_text())
        self.assertEqual(given["files"], ["controls.txt", "last-run.log", "options.txt"])
        self.assertEqual(given["args"][:2], ["--mute", "--frames"])
        return given["args"], given["env"]

    def test_match(self):
        with patch.dict(os.environ, KR_MAPLE_MEMORY="saves", SWD_FRESH_INPUT="1"):
            told, _, outcome = self.begin(kind="match", players=3, jitter_ms=0, rollback=6, input_delay=3)
        self.assertEqual(told["test"], "match")
        told = outcome()
        self.assertEqual((told["exit"], told["frames"], told["the_same_game"]), ([0] * 3, [6600] * 3, True))
        self.assertNotIn("first_difference_at_frame", told)
        self.assertEqual(told["said"]["A"][0], "OpenGL 9.9 made up")
        inputs = set()
        for name in "ABC":
            args, env = self.started_with(name)
            self.assertEqual(args[args.index("--rollback") + 1], "6")
            self.assertNotIn("--unthrottled", args)
            if name == "A":
                self.assertEqual(args[args.index("--host"):], ["--host", "127.0.0.1:0", "--online-players", "3", "--input-delay", "3"])
            else:
                self.assertEqual(args[args.index("--join"):], ["--join", "127.0.0.1:40123"])
            self.assertEqual(sorted(env), ["KR_NET_LAG", "KR_PLAY_INPUT", "KR_PLAY_NO_BOXES", "KR_STATE_HASHES"])
            self.assertEqual(env["KR_NET_LAG"], "40:0")
            inputs.add(env["KR_PLAY_INPUT"])
        self.assertEqual(len(inputs), 3)

    def test_match_that_parts(self):
        (self.home / "wrong").touch()
        _, _, outcome = self.begin(kind="match", delay_ms=0, jitter_ms=0, rollback=0, fast=True)
        told = outcome()
        self.assertEqual((told["the_same_game"], told["first_difference_at_frame"]), (False, 101))
        args, env = self.started_with("B")
        self.assertNotIn("KR_NET_LAG", env)
        self.assertNotIn("--rollback", args)
        self.assertIn("--unthrottled", args)

    def test_speed(self):
        (self.home / "options.txt").write_text("--bindings mine.txt\n--scale 3\n--aspect window\n--textures packs/one\n--memory saves\n", encoding="utf-8")
        _, _, outcome = self.begin(kind="speed", back=4)
        told = outcome()
        self.assertNotIn("the_same_game", told)
        self.assertIn("held to 60", told["said"]["A"][-1])
        args, env = self.started_with("A")
        self.assertEqual(args[3:], ["--scale", "3", "--aspect", "window", "--textures", str(self.home / "packs/one"), "--rollback-check", "4"])
        keys = env["KR_PLAY_INPUT"].split(",")
        self.assertEqual(keys[0], "1:+Tab")
        self.assertIn("4800:-Tab", keys)
        frames = [int(key.split(":")[0]) for key in keys]
        self.assertEqual(frames, sorted(frames))

    def test_only_numbers_in_range(self):
        _, ask, outcome = self.begin(kind="speed")
        outcome()
        for bad in (dict(kind="other"), {}, dict(kind="match", players=5), dict(kind="match", players=True), dict(kind="match", delay_ms="40"),
                    dict(kind="match", fast=1), dict(kind="speed", back=-1), dict(kind="speed", game="other")):
            with self.subTest(bad=bad):
                self.assertIsInstance(ask("test", **bad), str)
        self.assertFalse(ask("result")["running"])                      # The last one is still there to be read.
        ask("stop")
        self.assertIn("call test first", ask("result"))

    def test_one_at_a_time_and_an_end(self):
        (self.home / "never ends").touch()
        told, ask, outcome = self.begin(kind="match")
        self.assertTrue(told["running"])
        for name in ("test", "start"):
            self.assertIn("already running", ask(name, **({"kind": "speed"} if name == "test" else {})))
        self.assertTrue(ask("result")["running"])
        with patch.object(mcp.Test, "SECONDS", 0):
            told = outcome()
        self.assertIn("stopped", told)
        self.assertFalse(told["the_same_game"])
        with patch.object(mcp.Test, "own_copy", return_value=sys.executable):
            ask("test", kind="speed")
        folder = Path(self.player.test.temp.name)
        self.assertTrue(folder.is_dir())
        self.assertTrue(ask("stop")["stopped"])
        self.assertFalse(folder.exists())


if __name__ == "__main__":
    unittest.main()
