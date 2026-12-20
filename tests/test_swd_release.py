"""Offline release checks using in-memory responses and synthetic ZIPs."""

from dataclasses import replace
import hashlib
from io import BytesIO
import json
from pathlib import Path
import stat
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import swd_release as swd  # noqa: E402


TAG = "v0.10.0"
ROOT = f"OpenDemolition-{TAG}-source"
URL = f"https://github.com/CodaLilitari/OpenDemolition/releases/download/{TAG}/{ROOT}.zip"


def package(*entries):
    data = BytesIO()
    with zipfile.ZipFile(data, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr(f"{ROOT}/tools/example.py", b"raise AssertionError('never run')")
        for entry in entries:
            archive.writestr(entry, b"extra")
    return data.getvalue()


class ReleaseTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work = Path(tmp.name) / "empty folder"
        self.work.mkdir()
        self.approve(package())
        # Substitute the entire transport, including for unexpected requests.
        mock = patch.object(swd.urllib.request, "build_opener")
        self.addCleanup(mock.stop)
        self.open = mock.start().return_value.open
        self.open.side_effect = self.respond

    def approve(self, data):
        self.data = data
        digest = "sha256:" + hashlib.sha256(data).hexdigest()
        self.release = swd.Release(TAG, len(data), digest)
        self.asset = dict(name=ROOT + ".zip", size=len(data), digest=digest,
                          browser_download_url=URL, state="uploaded")
        self.info = dict(tag_name=TAG, draft=False, prerelease=False, assets=[self.asset])

    def respond(self, request, timeout):
        self.assertNotIn("Authorization", request.headers)
        self.assertTrue(0 < timeout <= 10)
        if request.full_url == "https://api.github.com/repos/CodaLilitari/OpenDemolition/releases/latest":
            return BytesIO(json.dumps(self.info).encode())
        self.assertEqual(request.full_url, URL)
        return BytesIO(self.data)

    def test_only_new_stable_versions(self):
        self.assertEqual(swd.version(TAG), (0, 10, 0))
        self.assertEqual(swd.latest("v0.9.0"), self.release)
        self.assertIsNone(swd.latest(TAG))
        self.assertIsNone(swd.latest("v1.0.0"))
        for key in ("draft", "prerelease"):
            with patch.dict(self.info, {key: True}):
                self.assertIsNone(swd.latest("v0.1.0"))
        for tag in (None, "dev", "v1.2", "v1.2.3+dev", "v1.0.0/../x", "v1.0.1-rc"):
            with self.assertRaises(ValueError):
                swd.version(tag)

    def test_asset_metadata(self):
        for change in (dict(name="source.zip"), dict(size=-1), dict(size=True), dict(state="new"),
                       dict(size=swd.MAX_ZIP + 1), dict(digest=None), dict(digest="sha256:abc"),
                       dict(browser_download_url="https://example.invalid/file")):
            with self.subTest(change=change), patch.dict(self.asset, change), self.assertRaises(ValueError):
                swd.latest("v0.1.0")
        self.info["assets"].append(self.asset)
        with self.assertRaises(ValueError):
            swd.latest("v0.1.0")

    def test_fresh_approval_includes_asset(self):
        for change in (dict(tag="v0.2.0"), dict(size=1), dict(digest="sha256:" + "a" * 64)):
            with self.assertRaises(ValueError):
                swd.fetch_source(replace(self.release, **change), self.work)
        self.assertEqual(self.open.call_count, 3)  # metadata only
        self.assertFalse(list(self.work.iterdir()))

    def test_redirects_and_timeout(self):
        redirect = swd._AssetRedirect().redirect_request
        source = swd.urllib.request.Request(URL)
        cdn = "https://release-assets.githubusercontent.com/file"
        self.assertEqual(redirect(source, None, 302, "", {}, cdn).full_url, cdn)
        for target in ("https://example.invalid/file", cdn.replace("https:", "http:")):
            with self.assertRaises(ValueError):
                redirect(source, None, 302, "", {}, target)
        with patch.object(swd.time, "monotonic", side_effect=[0, 100]), self.assertRaises(TimeoutError):
            swd.fetch_source(self.release, self.work)
        self.assertFalse(list(self.work.iterdir()))

    def test_verified_source_tree(self):
        paths = (".github/workflows/check.yml", "native/online-us-v1.001.csv",
                 "native/swd_online.c", "native/online_menu.h")
        self.approve(package(*(f"{ROOT}/{path}" for path in paths)))
        dest = swd.fetch_source(swd.latest("v0.9.1"), self.work)
        self.assertEqual(self.open.call_count, 3)
        self.assertEqual(list(self.work.iterdir()), [dest])
        self.assertEqual(dest.name, ROOT)
        for path in paths:
            self.assertEqual((dest / path).read_bytes(), b"extra")
        self.assertTrue((dest / "tools/example.py").is_file())
        with self.assertRaises(ValueError):
            swd.fetch_source(self.release, self.work)
        self.assertEqual(self.open.call_count, 3)

    def test_corruption_and_bounds(self):
        data = self.data
        for invalid in (data[:-1], data + b"x", b"x" + data[1:]):
            self.data = invalid
            with self.assertRaises(ValueError):
                swd.fetch_source(self.release, self.work)
            self.assertFalse(list(self.work.iterdir()))
        self.approve(b"invalid ZIP")
        with self.assertRaises(ValueError):
            swd.fetch_source(self.release, self.work)
        self.approve(package())
        for name in ("MAX_FILES", "MAX_TREE"):
            with patch.object(swd, name, 0), self.assertRaises(ValueError):
                swd.fetch_source(self.release, self.work)
        self.assertFalse(list(self.work.iterdir()))

    def test_unsafe_paths_and_links(self):
        link = zipfile.ZipInfo(f"{ROOT}/linked")
        link.external_attr = (stat.S_IFLNK | 0o777) << 16
        reparse = zipfile.ZipInfo(f"{ROOT}/junction")
        reparse.external_attr = stat.FILE_ATTRIBUTE_REPARSE_POINT
        bad = ("../file", r"..\file", "nested/../../file", "C:/file", "file:stream",
               "con.txt", "AUX", "COM1", "name./file", "name /file", "tools/EXAMPLE.py",
               ".git/config", "a/" * 30 + "file")
        for entry in [link, reparse, "other/file", "/file"] + [f"{ROOT}/{name}" for name in bad]:
            self.approve(package(entry))
            with self.subTest(entry=entry), self.assertRaises(ValueError):
                swd.fetch_source(self.release, self.work)
            self.assertFalse(list(self.work.iterdir()))


if __name__ == "__main__":
    unittest.main()
