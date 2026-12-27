#!/usr/bin/env python3
"""Make a separate local copy of a replacement pack with a few opt-in filters.

    python -B tools/prepare_hd_pack.py textures-upscaled textures-tuned

The PNG bytes stay untouched. Katana recognises two optional filename prefixes
when it loads the images. Only exact matches for inspected 4x images get new
prefixes. For a few soft lights, keep the original falloff by appending .off
to exact matches of the over-sharpened replacements. A pack author may opt in
other images by hand. Keep both packs local.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import tempfile


# Original decoded texture digest -> filter and SHA-256 of the 4x replacement.
# Three dithered cloud gradients, the radar and two gauge layers. Do not
# retouch another artist's version of the same surface just because it fits.
REVIEWED = {
    "c6bf7853a26c6f27": ("gradient", "83dd7f5abedc1556a96e086ffae6bbd301862c5982acca7e40f2e7f6e49b54f9"),
    "1239c5d5af2f5f23": ("gradient", "1825b7613f4831b01206f1189c314b8f98ac01ec46687129caa705de569c4ee4"),
    "8eee7d677bacce67": ("gradient", "6685012fabc6448579cf194f52e5247d033c23645bf69511ccc4f8375edb76a6"),
    "96703e8e0d9ee80d": ("coverage", "7718f9dc35f964a2360f74636d86aae1787759fbc039e40931b80ded4ba65e1a"),
    "3ab5855cabaadc75": ("coverage", "16d2b0d9a3a296e512da65dfb2c77271d4ac7c60e5e8169e245a1cf6722d640e"),
    "472309eadb50afe5": ("coverage", "224cdff695030564c4081954c968f6eaaab975191f92ca803d4b8f8b266489f8"),
}

# These small translucent lights use brightness to set the falloff. Turning a
# gradient into a sharp disc enlarges the core, especially in additive draws.
# Leave unrecognised artwork alone, even when its game texture key is the same.
SOFT_LIGHTS = {
    "03507c251a14c34a": "eda1b4a58020cbe34c3dc02818e157f68ce78618a1d7226c3db8062c2b402b09",
    "0632594e5117b736": "422ac1714f5edfed9c8cf2bff9619c58bb46450e3b1fd1062705e94098d0129a",
    "257253730377dba0": "399e24eed8a3f780920352254b6a8664ca4cb220f0b2234c21d0d19297ef6f56",
    "268a2c70a47b1b3d": "b311d14ac15e813a7d3727be31ba852a9d838381904812e0103797f7fc742235",
    "397e0a483dc042bd": "5baf5de4936d8812a8e5e907aa82b44f2477b5e31653e71bfb7c7f870b4070e5",
    "5450a74c1ca5bd2d": "62fcdde39724d4673d07a4c8df82d45ba993bd161c37a69e79d807bab699e69b",
    "5d20c8f2332ab730": "9f88a4a31346964fc0dca49537013e3df087d015ea10c841caca642ccfb966e8",
    "80419d5f71fe5f4e": "2883b5914a3c6ee052dc3d176028f3fa6a52acb264315d768d224b1b04bb5ad2",
    "898da4c762e129fd": "7afbe4e346352b91861c9347ffc7353591ca5ff5eac07ca52a6bcc832c5e9f6d",
    "a11ac5733d5c9810": "82aa8568fb35776000cc48aaf2bd05bf673980d2d5b35e6344c8ecfc9ce94383",
    "aaacfeab7cd6adad": "e0a0e86e623ef578a5e6148f1393e2d4d46667fbaf2723d1af88d68e81ef1c7a",
    "fa42e05736022471": "71d0437f3369cbace775b702f9c7bd24f272bf7c9c2e2af2d1d76593acdf356e",
}
NAME = re.compile(r"(?<![a-f0-9])([a-f0-9]{16})\.png\Z", re.IGNORECASE)


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as src:
        for block in iter(lambda: src.read(1024 * 1024), b""):
            sha.update(block)
    return sha.hexdigest()


def prepare(source, destination):
    source = source.resolve(strict=True)
    if destination.is_symlink() or destination.exists():
        raise ValueError("Choose a new output folder. An existing folder cannot be replaced.")
    destination = destination.resolve()
    if source in destination.parents:
        raise ValueError("Keep the new pack outside the input folder.")
    if any(p.name.casefold() == ".git" or os.path.lexists(p / ".git") for p in (destination, *destination.parents)):
        raise ValueError("Keep texture packs outside Git checkouts.")
    files = {}
    for path in sorted(source.iterdir()):
        match = NAME.search(path.name)
        if not match:
            continue
        if path.is_symlink() or not path.is_file():
            raise ValueError(f"Expected a regular PNG file at {path}")
        key = match[1].lower()
        if key in files:
            raise ValueError(f"Duplicate texture key {key} in {files[key].name} and {path.name}")
        files[key] = path
    if not files:
        raise ValueError("No digest-named replacement PNGs in the input folder.")
    tagged = []
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as stage:
        pack = Path(stage) / "pack"
        pack.mkdir()
        for key, src in files.items():
            sha = digest(src)
            name = src.name
            if SOFT_LIGHTS.get(key) == sha:
                name += ".off"
                tagged.append(name)
            elif key in REVIEWED and sha == REVIEWED[key][1] and not name.startswith(("kr-gradient-", "kr-coverage-")):
                name = f"kr-{REVIEWED[key][0]}-{name}"
                tagged.append(name)
            dst = pack / name
            shutil.copyfile(src, dst)
            if digest(dst) != sha:
                raise OSError(f"Copy failed verification for {name}")
        if destination.exists() or destination.is_symlink():
            raise FileExistsError(destination)
        pack.rename(destination)
    return len(files), tagged


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    try:
        count, tagged = prepare(args.source, args.destination)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    for name in tagged:
        print(name)
    lights = sum(name.endswith(".off") for name in tagged)
    print(f"Verified {count} copies. Added {len(tagged) - lights} filter tags. "
          f"Kept {lights} original lights. Select {args.destination} in Setup.")


if __name__ == "__main__":
    main()
