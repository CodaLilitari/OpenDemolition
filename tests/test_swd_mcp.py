"""Exercise the offline MCP adapter with a synthetic player and no game data."""

import base64
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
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
                         ["start", "state", "step", "screenshot", "stop"])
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


if __name__ == "__main__":
    unittest.main()
