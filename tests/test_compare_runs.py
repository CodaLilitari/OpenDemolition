"""Compare synthetic case summaries without a game, disc or compiler."""

import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from tools import compare_runs as compare


def records():
    for name in compare.check.CASES:
        row = dict.fromkeys(compare.COMMON, 0)
        row.update(case=name, hits={"one": 1, "two": 2}, probes={"different": 3})
        if name in compare.check.LOADED:
            row["resources"] = []
        if name in compare.check.motion.CASES:
            row["motion"] = {}
        if name == "steer":
            row["comparisons"] = {}
        yield json.dumps(row)


class ReportComparison(unittest.TestCase):
    def read(self, rows, encoding="utf-8"):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "test.jsonl"
            path.write_bytes(("\r\n".join(rows) + "\r\n").encode(encoding))
            return compare.read_report(path)

    def test_reference_covers_current_cases(self):
        values = json.loads(compare.REFERENCE.read_text(encoding="utf-8"), object_pairs_hook=compare.unique_object)
        self.assertEqual(set(values), set(compare.check.CASES))
        for signature in values.values():
            self.assertRegex(signature, r"^[0-9a-f]{64}$")

    def test_format_and_record_order_are_irrelevant(self):
        rows = list(records())
        expected = self.read(rows)
        alternate = [json.dumps(json.loads(line), sort_keys=True, separators=(",", ":"))
                     for line in reversed(rows)]
        for encoding in ("utf-8-sig", "utf-16"):
            with self.subTest(encoding=encoding):
                actual = self.read(alternate, encoding)
                self.assertEqual(list(compare.differences(actual, expected)), [])

    def test_reference_identifies_only_the_changed_case(self):
        cases = self.read(records())
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "reference.json"
            path.write_text(json.dumps({k: compare.digest(v) for k, v in cases.items()}), encoding="utf-8")
            with patch.object(compare, "REFERENCE", path):
                self.assertEqual(list(compare.differences(cases)), [])
                cases["logos"]["cycles"] += 1
                self.assertEqual(list(compare.differences(cases)), ["logos differs from the reference"])

    def test_reports_case_and_changed_fields_without_values(self):
        left, right = self.read(records()), self.read(records())
        right["logos"]["hits"]["one"] = True  # JSON true differs from the number 1.
        right["logos"]["probes"]["different"] = 4
        right["steer"]["new"] = None
        self.assertEqual(list(compare.differences(left, right)),
                         ["logos differs in hits, probes", "steer differs in new"])

    def test_ambiguous_or_truncated_input_is_an_error(self):
        rows = list(records())
        for broken in (rows[:-1], rows + [rows[-1]], rows + ['{"case":"unknown"}'],
                       [rows[0].replace('"one": 1', '"one": 0, "one": 1')] + rows[1:],
                       [rows[0].replace('"one": 1', '"one": NaN')] + rows[1:],
                       [rows[0].replace('"one": 1', '"one": 1e9999')] + rows[1:],
                       rows + ["[]"], rows + ["{"], []):
            with self.assertRaises(ValueError):
                self.read(broken)

    def test_matching_incomplete_reports_are_rejected(self):
        for name, key in (("frames", "motion"), ("steer", "comparisons"), ("desert", "resources"),
                          ("logos", "probes"), ("shell", "sq")):
            rows = [json.loads(line) for line in records()]
            row = next(r for r in rows if r["case"] == name)
            del row[key]
            with self.assertRaisesRegex(ValueError, f"{name} missing {key}"):
                self.read(map(json.dumps, rows))
