"""Check public OpenDemolition releases and stage an approved source tree.

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""

from dataclasses import dataclass
import hashlib
from io import BytesIO
import json
from pathlib import Path
import re
import shutil
import stat
import tempfile
import time
from urllib.parse import urlsplit
import urllib.request
import zipfile

REPO = "CodaLilitari/OpenDemolition"
API = f"https://api.github.com/repos/{REPO}/releases/latest"
DOWNLOAD = f"https://github.com/{REPO}/releases/download"
MAX_ZIP = 32 * 1024 * 1024
MAX_TREE = 128 * 1024 * 1024
MAX_FILES = 4096


def version(tag: str) -> tuple[int, ...]:
    if not isinstance(tag, str) or not re.fullmatch(r"v[0-9]{1,6}\.[0-9]{1,6}\.[0-9]{1,6}", tag):
        raise ValueError("Expected a stable release tag such as v0.1.0")
    return tuple(map(int, tag[1:].split(".")))


@dataclass(frozen=True)
class Release:
    tag: str
    size: int
    digest: str

    @property
    def name(self) -> str:
        return f"OpenDemolition-{self.tag}-source.zip"


class _AssetRedirect(urllib.request.HTTPRedirectHandler):
    """Only the download endpoint needs GitHub's release asset CDN."""

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        url = urlsplit(newurl)
        if (not req.full_url.startswith(DOWNLOAD + "/") or url.scheme != "https" or
                url.netloc not in ("release-assets.githubusercontent.com", "objects.githubusercontent.com")):
            raise ValueError("Unexpected release redirect")
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def _read(url: str, limit: int) -> bytes:
    request = urllib.request.Request(url, headers={"User-Agent": "OpenDemolition-updater"})
    opener = urllib.request.build_opener(_AssetRedirect())
    deadline = time.monotonic() + (10 if url == API else 90)
    data = BytesIO()
    with opener.open(request, timeout=5 if url == API else 10) as response:
        while chunk := response.read1(128 * 1024):
            if time.monotonic() > deadline:
                raise TimeoutError("Release request timed out")
            if data.tell() + len(chunk) > limit:
                raise ValueError("Release response exceeds its size limit")
            data.write(chunk)
    return data.getvalue()


def latest(current: str) -> Release | None:
    return _latest(version(current))


def _latest(installed: tuple[int, ...] = ()) -> Release | None:
    info = json.loads(_read(API, 1024 * 1024))
    if not isinstance(info, dict) or any(type(info.get(k)) is not bool for k in ("draft", "prerelease")):
        raise ValueError("Invalid release metadata")
    if info["draft"] or info["prerelease"]:
        return None
    tag = info.get("tag_name")
    if version(tag) <= installed:
        return None
    name = f"OpenDemolition-{tag}-source.zip"
    assets = info.get("assets")
    if not isinstance(assets, list) or not all(isinstance(a, dict) for a in assets):
        raise ValueError("Missing release assets")
    matches = [a for a in assets if a.get("name") == name]
    if len(matches) != 1:
        raise ValueError("Expected one matching OpenDemolition source ZIP")
    asset = matches[0]
    size, digest = asset.get("size"), asset.get("digest")
    if (asset.get("state") != "uploaded" or type(size) is not int or not 0 < size <= MAX_ZIP or
            not isinstance(digest, str) or not re.fullmatch(r"sha256:[0-9a-f]{64}", digest) or
            asset.get("browser_download_url") != f"{DOWNLOAD}/{tag}/{name}"):
        raise ValueError("Invalid release asset metadata")
    return Release(tag, size, digest)


def _component(name: str) -> bool:
    # A portable source filename. Reject separators, drive prefixes, streams,
    # trailing dots/spaces, NT device names and short-name aliases on all hosts.
    return bool(re.fullmatch(r"[-a-zA-Z0-9_. ]{1,160}", name)
                and not name.endswith((" ", ".")) and name.lower() != ".git"
                and not re.fullmatch(r"CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9]",
                                     name.partition(".")[0].rstrip().upper()))


def _unpack(archive: zipfile.ZipFile, root: Path) -> None:
    if not 0 < len(archive.infolist()) <= MAX_FILES:
        raise ValueError("Unexpected ZIP entry count")
    remaining = MAX_TREE
    names = set()
    for entry in archive.infolist():
        parts = entry.orig_filename.removesuffix("/").split("/")
        kind = stat.S_IFMT(entry.external_attr >> 16)
        if (entry.orig_filename != entry.filename or parts[0] != root.name or
                len(parts) > 24 or not all(map(_component, parts)) or
                kind not in (0, stat.S_IFDIR if entry.is_dir() else stat.S_IFREG) or
                entry.external_attr & stat.FILE_ATTRIBUTE_REPARSE_POINT or entry.flag_bits & 1 or
                entry.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED)):
            raise ValueError("Unexpected source ZIP entry")
        name = "/".join(parts).lower()
        if name in names or not 0 <= entry.file_size <= remaining:
            raise ValueError("Duplicate or oversized source ZIP entry")
        names.add(name)
        remaining -= entry.file_size
        path = root.joinpath(*parts[1:])
        if entry.is_dir():
            path.mkdir(parents=True, exist_ok=True)
            continue
        if path == root:
            raise ValueError("Missing source folder")
        path.parent.mkdir(parents=True, exist_ok=True)
        with archive.open(entry) as source, path.open("xb") as output:
            shutil.copyfileobj(source, output)
            if output.tell() != entry.file_size:
                raise ValueError("Truncated source file")
    if remaining == MAX_TREE:
        raise ValueError("Empty source ZIP")


def fetch_source(approved: Release, work: Path) -> Path:
    """Recheck approval, verify bytes, then unpack into an empty temporary folder."""
    info = work.lstat()
    if (not stat.S_ISDIR(info.st_mode) or
            getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT or
            any(work.iterdir())):
        raise ValueError("Expected a new empty working folder")
    release = _latest()
    if release is None or release != approved:
        raise ValueError("Release changed since approval. Check for updates again.")
    data = _read(f"{DOWNLOAD}/{release.tag}/{release.name}", release.size)
    if len(data) != release.size or "sha256:" + hashlib.sha256(data).hexdigest() != release.digest:
        raise ValueError("Source ZIP size or SHA-256 mismatch")
    dest = work / release.name.removesuffix(".zip")
    try:
        with tempfile.TemporaryDirectory(dir=work) as tmp, zipfile.ZipFile(BytesIO(data)) as archive:
            root = Path(tmp) / dest.name
            _unpack(archive, root)
            root.rename(dest)
    except zipfile.BadZipFile as exc:
        raise ValueError("Invalid source ZIP") from exc
    return dest
