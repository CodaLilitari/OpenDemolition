"""Opt-in checks and side-by-side upgrades for OpenDemolition source releases.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

from pathlib import Path
import json
import os
import shutil
import tempfile
import time

import swd_install as installer
import swd_release as releases

BASE = installer.BASE
VERSION = installer.VERSION


def current(folder):
    marker = folder / VERSION
    if not marker.is_file():
        # An existing unmarked player predates versioned setup. Opening a
        # different launcher must never silently upgrade its reported version.
        return BASE if installer.player_path(folder).exists() else installer.source_version(installer.ROOT)
    tag = marker.read_text(encoding="ascii").strip()
    releases.version(tag)
    return tag


def enabled(home):
    return (home / "auto-update.txt").is_file()


def enable(home, on):
    home.mkdir(parents=True, exist_ok=True)
    marker = home / "auto-update.txt"
    if on:
        marker.touch()
    else:
        marker.unlink(missing_ok=True)


def check(home, folder, force=False):
    stamp = home / "last-update-check"
    if not force:
        if not enabled(home):
            return None
        if stamp.is_file() and 0 <= time.time() - stamp.stat().st_mtime < 86400:
            return None
    release = releases.latest(current(folder))
    home.mkdir(parents=True, exist_ok=True)
    stamp.touch()
    return release


def preferences(home):
    try:
        obj = json.loads((home / "launcher.json").read_text(encoding="utf-8"))
        if isinstance(obj, dict):
            return obj
    except (ValueError, OSError):
        pass
    return {}


def activate(home, folder, scale, fullscreen, sdl, cc, enhancements=None):
    home.mkdir(parents=True, exist_ok=True)
    data = dict(folder=str(folder), scale=scale, fullscreen=fullscreen,
                sdl=str(sdl) if sdl else None, cc=cc)
    if enhancements:
        data["enhancements"] = enhancements
    with tempfile.TemporaryDirectory(dir=home, prefix="settings-") as temp:
        pending = Path(temp) / "launcher.json"
        pending.write_text(json.dumps(data) + "\n", encoding="utf-8")
        pending.replace(home / "launcher.json")


def upgrade(home, old, approved, sdl, cc, progress, both=False):
    """Stage a complete player, or both of them. The caller switches launchers only after success."""
    if not installer.is_installed(old):
        raise ValueError("Complete setup and keep your disc image available before updating.")
    if releases.version(approved.tag) <= releases.version(current(old)):
        raise ValueError("This release is already installed or older than your player.")
    versions = (home / "versions").resolve()
    if any((p / ".git").exists() for p in (versions, *versions.parents)):
        raise ValueError("Store OpenDemolition updates outside a Git checkout.")
    versions.mkdir(parents=True, exist_ok=True)
    dest = versions / approved.tag
    if os.path.lexists(dest):
        raise FileExistsError(f"An update already exists at {dest}. Choose its player folder in setup.")
    image = Path((old / "disc.txt").read_text(encoding="utf-8").strip())
    with tempfile.TemporaryDirectory(dir=versions, prefix="update-") as scratch:
        work = Path(scratch)
        progress("Downloading and verifying " + approved.tag)
        source = releases.fetch_source(approved, work)
        if not all((source / f).is_file() for f in
                   ("OpenDemolition.pyw", "tools/swd_install.py", "tools/swd_setup.py",
                    "katana-recomp/tools/play.py", "data/known-files.json", "play/controls.txt")):
            raise ValueError("The release is missing the launcher or its build tools.")
        if (source / "VERSION.txt").is_file() and (
                source / "VERSION.txt").read_text(encoding="ascii").strip() != approved.tag:
            raise ValueError("The source version differs from the chosen release.")
        player = work / "player"
        try:
            installer.install(image, player, sdl, cc, progress, source=source, both=both)
        except installer.InstallError as exc:
            log = player / "setup.log"
            if log.is_file():
                log.replace(home / "last-update-build.log")
                raise installer.InstallError(f"Build failed. See {home / 'last-update-build.log'}") from exc
            raise
        progress("Copying VMU saves and controls")
        for path in [old / "controls.txt", old / "options.txt", *(old / "saves").glob("*.bin")]:
            if path.is_file() and not path.is_symlink() and path.resolve() == path.absolute():
                shutil.copyfile(path, player / path.relative_to(old))
        (player / VERSION).write_text(approved.tag + "\n", encoding="ascii")
        if not installer.is_installed(player):
            raise ValueError("Updated player is incomplete. Your current player is unchanged.")
        dest.mkdir()
        try:
            source.rename(dest / "source")
            player.rename(dest / "player")
        except OSError:
            # Move only this attempt's new source back into its temporary directory.
            if (dest / "source").exists():
                (dest / "source").rename(source)
            dest.rmdir()
            raise
    return dest / "player"
