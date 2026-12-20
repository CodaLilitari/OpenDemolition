"""Entry point installed as katana-recomp/tools/play.py in the release ZIP.

The v0.2.0 updater runs its old installer against the new ZIP's toolkit.
It passes a player name and disc label but no native menu arguments.
Keep Katana's original script beside this one, unchanged, as katana_play.py.
"""

from pathlib import Path
import sys


def build_args(args, root):
    args = list(args)
    if any(a.split("=", 1)[0] in ("--native", "--overrides") for a in args):
        return args
    # Only supply defaults for the exact invocation made by the old installer.
    legacy = ["--name", "OpenDemolition", "--disc-name", "Star Wars: Demolition (Dreamcast US V1.001)"]
    if any(args[i:i + len(legacy)] == legacy for i in range(len(args))):
        args.extend(["--overrides", str(root / "native/online-us-v1.001.csv"),
                     "--native", str(root / "native/swd_online.c")])
    return args


if __name__ == "__main__":
    from katana_play import main

    sys.exit(main(build_args(sys.argv[1:], Path(__file__).resolve().parents[2])))
