"""Small synthetic TERR forms. No disc data is included."""

import hashlib
from pathlib import Path
import struct
import tempfile
import unittest

from tools import inspect_exp as exp


def chunk(tag, body):
    return tag + struct.pack(">I", len(body)) + body + b"\0" * (len(body) & 1)


def form(kind, *children):
    return chunk(b"FORM", kind + b"".join(children))


def header(xrtp=0, junc=1, bundles=1, objects=1):
    return chunk(b"HEAD", struct.pack(">5H", 48, xrtp, junc, bundles, objects) + bytes(18))


TABLE = (struct.pack("<6I", 3, 24, 1, 52, 2, 64)
         + struct.pack("<4I", 16, 20, 24, 28) + bytes(12)
         + struct.pack("<2I", 8, 12) + bytes(4)
         + struct.pack("<3I", 12, 16, 20) + bytes(8))
ANM = chunk(b"ANM ", b"a")
XOBF = form(b"XOBF", chunk(b"BIN ", TABLE), ANM)
OBJECT = form(b"OBJ ", chunk(b"HEAD", b"odd"), chunk(b"BSPI", b""))
JUNC = chunk(b"JUNC", b"")


def sample():
    return form(b"TERR", header(), JUNC, chunk(b"RSEG", b""), chunk(b"RSEG", b""), XOBF, OBJECT)


class ExpTests(unittest.TestCase):
    def test_endian_sizes_offsets_and_padding(self):
        data = sample()
        result = exp.inspect(data)
        self.assertEqual(result["objects"], 1)
        self.assertEqual(result["objects_with_bspi"], 1)
        self.assertEqual(result["chunks"]["RSEG"], 2)  # independent of JUNC
        bundle, = result["bundles"]
        self.assertEqual(bundle["size"], len(XOBF))
        self.assertEqual(bundle["offset"], data.index(b"XOBF") - 8)
        self.assertEqual(bundle["bin_offset"], data.index(TABLE))
        self.assertEqual(bundle["tables"][1], {"count": 1, "offset": 52})
        self.assertEqual(bundle["parts"], {"BIN": len(TABLE), "ANM": 1})

    def test_both_optional_children(self):
        with_sound = form(b"XOBF", chunk(b"BIN ", TABLE), ANM, chunk(b"SND ", b"abc"))
        obj = form(b"OBJ ", chunk(b"HEAD", b"x"))
        d = exp.inspect(form(b"TERR", header(), JUNC, with_sound, obj))
        self.assertEqual(d["objects_with_bspi"], 0)
        self.assertEqual(d["bundles"][0]["parts"]["SND"], 3)

    def test_boundaries_and_wrong_types(self):
        valid = sample()
        bad = [valid[:-1], valid + b"\0", valid.replace(b"TERR", b"BAD "),
               valid.replace(b"XOBF", b"????"), valid.replace(b"ANM ", b"BIN "),
               valid.replace(b"BSPI", b"HEAD"), valid.replace(b"odd\0", b"odd!"),
               valid.replace(b"JUNC", b"JUN\0"), valid.replace(b"BIN \0\0\0\x54", b"BIN \0\0\x01\0"),
               valid.replace(header(), header(junc=2)), valid.replace(header(), header(objects=0)),
               valid.replace(header(), header(xrtp=1)), valid.replace(header(), header(bundles=0)),
               form(b"TERR", header(), header(), JUNC, XOBF, OBJECT),
               form(b"TERR", header(), JUNC, XOBF, OBJECT, b"zz"),
               form(b"TERR", header(), JUNC, XOBF, chunk(b"FORM", b"ab")),
               form(b"TERR", header(), JUNC, XOBF, form(b"OBJ ", b"HEAD\0\0\0\x01z"))]
        for i, data in enumerate(bad):
            with self.subTest(i=i), self.assertRaises(ValueError):
                exp.inspect(data)

    def test_bin_offsets_are_relative_to_payload(self):
        for offset in (0, 4, 25, len(TABLE), 0xFFFFFFFF):
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                exp.inspect(sample().replace(TABLE, TABLE[:4] + struct.pack("<I", offset) + TABLE[8:]))

    def test_counts_and_terminal_record_boundaries(self):
        for pos, value in [(0, 0xFFFFFFFF), (8, 4), (16, 5), (28, 16),
                           (36, 27), (56, 13), (64, 8), (72, 19)]:
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                bad = TABLE[:pos] + struct.pack("<I", value) + TABLE[pos + 4:]
                exp.inspect(sample().replace(TABLE, bad))
        missing = form(b"XOBF", chunk(b"BIN ", TABLE[:72]), ANM)
        with self.assertRaises(ValueError):
            exp.inspect(form(b"TERR", header(), JUNC, missing, OBJECT))

    def test_manifest_extent_hash_and_read_only_behavior(self):
        with tempfile.TemporaryDirectory() as tmp:
            track = Path(tmp) / "track.iso"
            manifest = Path(tmp) / "index.tsv"
            data = sample()
            source = bytes(exp.SECTOR) + data + b"padding"
            track.write_bytes(source)
            sha = hashlib.sha256(data).hexdigest()
            manifest.write_text(f"lba\tsize\tsha256\tpath\n{exp.TRACK_LBA+1}\t{len(data)}\t{sha}\t/T.EXP\n",
                                encoding="ascii")
            entry, = exp.survey(track, manifest)
            self.assertEqual(entry["path"], "/T.EXP")
            self.assertEqual(track.read_bytes(), source)
            for broken in (source[:-8], source.replace(b"odd", b"new")):
                track.write_bytes(broken)
                with self.assertRaisesRegex(ValueError, "truncated or SHA-256"):
                    list(exp.survey(track, manifest))
