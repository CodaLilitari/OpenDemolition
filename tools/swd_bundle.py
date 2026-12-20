"""Build the updater ZIP from two Git tar archives, without reading untracked files.

Run with Python 3.10+ and a new output path outside Git. See docs/play.md.
"""

import argparse
from pathlib import Path
import tarfile
import zipfile

import swd_release


def sources(path):
    result = {}
    with tarfile.open(path, "r:") as archive:
        for entry in archive:
            if entry.isdir():
                continue
            if not entry.isfile() or entry.name in result:
                raise ValueError(f"Unexpected archive member {entry.name}")
            result[entry.name] = (archive.extractfile(entry).read(), entry.mode)
    return result


def package(game, katana, dest):
    files = sources(game)
    tag = files["VERSION.txt"][0].decode("ascii").strip()
    swd_release.version(tag)
    root = f"OpenDemolition-{tag}-source"
    if dest.name != root + ".zip":
        raise ValueError(f"Expected {root}.zip")
    tools = sources(katana)
    # Keep the old updater's fixed entry point, even for v0.2.0 installations.
    if "tools/katana_play.py" in tools or any(f.startswith("katana-recomp/") for f in files):
        raise ValueError("Unexpected toolkit layout")
    tools["tools/katana_play.py"] = tools["tools/play.py"]
    tools["tools/play.py"] = files["tools/swd_bundle_play.py"]
    files.update(("katana-recomp/" + name, value) for name, value in tools.items())
    with zipfile.ZipFile(dest, "x") as output:
        for name, (body, mode) in sorted(files.items()):
            entry = zipfile.ZipInfo(f"{root}/{name}")
            entry.create_system = 3
            entry.external_attr = (0o100755 if mode & 0o111 else 0o100644) << 16
            output.writestr(entry, body, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("game", "katana", "dest"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    package(args.game, args.katana, args.dest)
