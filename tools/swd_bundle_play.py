"""Entry point installed as katana-recomp/tools/play.py in the release ZIP.

An installed release updates by running its own installer against the new ZIP's
toolkit. v0.2.0's passes a player name and disc label but no native menu arguments,
and neither it nor v0.3.0's asks for a build that goes on past compiler warnings.
Keep Katana's original script beside this one, unchanged, as katana_play.py.
"""

from pathlib import Path
import sys


def build_args(args, root):
    args = list(args)
    # Only supply defaults for the exact invocation the installers make.
    installer = ["--name", "OpenDemolition", "--disc-name", "Star Wars: Demolition (Dreamcast US V1.001)"]
    if not any(args[i:i + len(installer)] == installer for i in range(len(args))):
        return args
    if not any(a.split("=", 1)[0] in ("--native", "--overrides") for a in args):
        args.extend(["--overrides", str(root / "native/online-us-v1.001.csv"),
                     "--native", str(root / "native/swd_online.c")])
    if "--allow-warnings" not in args:
        args.append("--allow-warnings")
    return args


if __name__ == "__main__":
    from katana_play import main

    sys.exit(main(build_args(sys.argv[1:], Path(__file__).resolve().parents[2])))
