"""Entry point installed as katana-recomp/tools/play.py in the release ZIP.

An installed release updates by running its own installer against the new ZIP's
toolkit, and asks only for what it knew of: v0.2.0's names none of our native code,
v0.3.0's and v0.3.1's the Online menu alone, v0.4.0's nothing in port/, and neither
v0.2.0's nor v0.3.0's asks for a build that goes on past compiler warnings. This adds
the rest of what this release's native/player.csv lists and selects the C program.
Current standalone commands and the optional reference use Katana directly.
Keep Katana's original script beside this one, unchanged, as katana_play.py.
"""

import csv
from pathlib import Path
import sys

FLAGS = ("--overrides", "--native")


def build_args(args, root):
    args = list(args)
    # Only complete the exact invocation the installers make.
    installer = ["--name", "OpenDemolition", "--disc-name", "Star Wars: Demolition (Dreamcast US V1.001)"]
    if {"--standalone", "--translate"} & set(args) or not any(args[i:i + len(installer)] == installer for i in range(len(args))):
        return args
    with (root / "native/player.csv").open(encoding="ascii", newline="") as listing:
        ours = [(flag, root / "native" / row[column]) for row in csv.DictReader(listing)
                for flag, column in zip(FLAGS, ("table", "code"))]
    ours += [("--overrides", root / "native/port-us-v1.001.csv")]
    ours += [("--native", path) for path in sorted((root / "port").glob("*.c"))]
    standalone = (root / "tools/swd_build.py").is_file() or (root / "native/swd_program.c").is_file()
    if standalone:
        ours += [("--overrides", root / "native/program-us-v1.001.csv"), ("--native", root / "native/swd_program.c")]
    given = [Path(args[i + 1]).name for i, a in enumerate(args[:-1]) if a in FLAGS]
    given += [Path(a.split("=", 1)[1]).name for a in args if a.split("=", 1)[0] in FLAGS and "=" in a]
    # Someone's own choice of native code stays as it is.
    if set(given) <= {path.name for _, path in ours}:
        for flag, path in ours:
            if path.name not in given:
                args.extend([flag, str(path)])
        if standalone:
            # An old installer already checked its disc. Do not pass the disc's
            # executable, wait sites or redundant clock flags to a native build.
            if args and not args[0].startswith("-"):
                args.pop(0)
            args.insert(0, "--standalone")
            # Match the current installer's worker count and Windows subsystem.
            if not any(a == "--jobs" or a.startswith(("--jobs=", "-j")) for a in args):
                args.extend(["-j", "1"])
            if sys.platform == "win32" and "--gui" not in args:
                args.append("--gui")
            for option, value in (("--waits", str(root / "native/waits-us-v1.001.txt")),
                                  ("--define", "KR_FRAME_CLOCK"), ("--define", "KR_PATIENCE=KR_CPU_HZ")):
                for i in range(len(args) - 1):
                    if args[i:i + 2] == [option, value]:
                        del args[i:i + 2]
                        break
        elif not any(a == "--waits" or a.startswith("--waits=") for a in args):
            args.extend(["--waits", str(root / "native/waits-us-v1.001.txt"),
                         "--define", "KR_FRAME_CLOCK", "--define", "KR_PATIENCE=KR_CPU_HZ"])
    if "--allow-warnings" not in args:
        args.append("--allow-warnings")
    return args


if __name__ == "__main__":
    from katana_play import main

    sys.exit(main(build_args(sys.argv[1:], Path(__file__).resolve().parents[2])))
elif __name__ == "play":
    # Importers (including Katana's own tests) need the original module and
    # its globals. Only the command-line entry point adapts old installers.
    import katana_play

    sys.modules[__name__] = katana_play
