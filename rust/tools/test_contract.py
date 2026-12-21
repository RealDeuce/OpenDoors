"""Require the reviewed mapping to cover the whole native surface."""
import csv
import json
from pathlib import Path
import re
import unittest

from check_abi import C_MACROS, CONTRACT, ROOT, SYS, probe_sources

TABLE = ROOT / "rust/contract.tsv"


class Contract(unittest.TestCase):
    def test_dispositions(self):
        native = json.loads(CONTRACT.read_text())["coverage"]
        expected = {(i["kind"], i["name"]): ",".join(i["platforms"]) for i in native}
        expected["control-field", "od_hot_function"] = "windows,unix,dos16,dos32"
        with TABLE.open() as stream:
            rows = list(csv.DictReader(stream, delimiter="\t"))
        actual = {(i["kind"], i["name"]): i["platforms"] for i in rows}
        self.assertEqual(len(rows), len(actual), "duplicate disposition")
        self.assertEqual(expected, actual)
        for item in rows:
            self.assertTrue(item["test"], item)
            self.assertTrue(item["disposition"], item)
            self.assertIn(item["layer"], ("adapter", "raw", "native"), item)
            if item["name"] in C_MACROS:
                self.assertEqual(item["layer"], "native", item)

    def test_safe_mappings_track_live_calls_and_fields(self):
        backend = ROOT / "rust/opendoors/src/backend/v6"
        code = "\n".join(path.read_text(encoding="utf-8") for path in backend.glob("*.rs"))
        with TABLE.open() as stream:
            rows = list(csv.DictReader(stream, delimiter="\t"))
        for kind, pattern in (("function", r"sys::(od_\w+)\("),
                              ("control-field", r"\(\*\w+\)\.(\w+)")):
            declared = {item["name"] for item in rows
                        if item["kind"] == kind and item["layer"] == "adapter"}
            used = set(re.findall(pattern, code))
            with self.subTest(kind=kind):
                self.assertEqual(declared, used)

    def test_targets(self):
        for platform in ("unix", "windows"):
            with self.subTest(platform=platform):
                _, rust = probe_sources(platform)
                source = (SYS / "src" / f"{platform}.rs").read_text()
                self.assertIn("pub static mut od_control: tODControl;", source)
                self.assertIn("pub od_before_exit:", source)
                self.assertIn("offset_of!(tODControl, od_hot_function)", rust)
                self.assertIn("offset_of!(tODControl, user_credit)", rust)
                self.assertRegex(source, r'extern "C" \{\s+pub fn od_printf\(')
                abi = "system" if platform == "windows" else "C"
                self.assertRegex(source, rf'extern "{abi}" \{{\s+pub fn od_init\(')
                if platform == "windows":
                    self.assertIn("pub fn od_parse_cmd_line_cons", source)
                    self.assertIn("#[repr(C, packed)]", source)
                for name in re.findall(r"std::hint::black_box\((\w+)", rust):
                    self.assertIn(f"pub fn {name}(", source)

    def test_windows_control_import(self):
        source = (SYS / "src/windows.rs").read_text()
        declaration = source.split("pub static mut od_control:", 1)[0]
        self.assertTrue(declaration.endswith(
            '#[cfg_attr(opendoors_windows_dll, link(name = "ODoorW", kind = "dylib"))]\n'
            'unsafe extern "C" {\n    '), "the DLL needs an imported data reference")


if __name__ == "__main__":
    unittest.main()
