"""Require the reviewed mapping to cover the whole native surface."""
import csv
import json
from pathlib import Path
import re
import unittest
from unittest.mock import patch

from check_abi import C_MACROS, CONTRACT, ROOT, SYS, probe_sources, static_link

TABLE = ROOT / "rust/contract.tsv"


class Contract(unittest.TestCase):
    def test_windows_manual_omits_unix_stream_options(self):
        import os
        import tempfile
        from manual import check_rustdoc

        pages = {"types.md": "", "DoorBuilder-local_stdio.md": "",
                 "DoorBuilder-eof_policy.md": ""}
        with tempfile.TemporaryDirectory() as work:
            with patch.dict(os.environ, CARGO_BUILD_TARGET="x86_64-pc-windows-msvc"):
                check_rustdoc(Path(work), pages)

    def test_sdk8_symbols(self):
        build = (SYS / "build.rs").read_text()
        for name in ("od_check_wildcat", "od_get_time_budget"):
            for target in ("unix", "windows"):
                with self.subTest(name=name, target=target):
                    ffi = (SYS / "src" / (target + ".rs")).read_text()
                    self.assertTrue(f"pub fn {name}(" in ffi, name)
            self.assertTrue(f'"{name}",' in build, name)

    def test_sdk_requires_override_api(self):
        build = (SYS / "build.rs").read_text()
        self.assertIn('"od_set_overrides",', build)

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
        for kind, pattern in (("function", r"sys::(od_\w+(?=\()|pdef_\w+|ODMPSEnable|ODConfigInit|ODLogEnable)\b"),
                              ("control-field", r"\(\*\w+\)\.(\w+)")):
            declared = {item["name"] for item in rows
                        if item["kind"] == kind and item["layer"] == "adapter"}
            used = set(re.findall(pattern, code))
            with self.subTest(kind=kind):
                self.assertEqual(declared, used)

    def test_public_capabilities(self):
        """Backend references alone cannot establish application coverage."""
        with TABLE.open(encoding="utf-8") as stream:
            expected = {row["name"] for row in csv.DictReader(stream, delimiter="\t")
                        if row["kind"] in {"function", "personality-function",
                                          "global", "personality-global", "control-field"}}
        crate = ROOT / "rust/opendoors"
        public = "\n".join(path.read_text(encoding="utf-8")
                           for path in (crate / "src").glob("*.rs"))
        methods = {f"{owner}::{method}"
                   for owner, body in re.findall(r"^impl(?:<'?\w+>)? (\w+)(?:<'?\w+>)? \{(.*?)^\}", public, re.M | re.S)
                   for method in re.findall(r"^    pub (?:const )?fn (\w+)", body, re.M)}
        covered = set()
        with (TABLE.parent / "capabilities.tsv").open(encoding="utf-8") as stream:
            for row in csv.DictReader(stream, delimiter="\t"):
                names = row["native"].split()
                with self.subTest(native=names):
                    self.assertTrue(names)
                    self.assertEqual(len(set(names)), len(names))
                    self.assertFalse(covered.intersection(names))
                    covered.update(names)
                    self.assertTrue(row["behavior"])
                    self.assertEqual(row["status"], "mapped")
                    test = (crate / "tests" / row["test"]).read_text(encoding="utf-8")
                    self.assertTrue(row["methods"].split())
                    for method in row["methods"].split():
                        owner, name = method.split("::")
                        self.assertIn(method, methods)
                        self.assertRegex(test, rf"(?:\.|{owner}::){name}\s*(?:\(|::<)")
                        page = ROOT / f"docs/reference/rust/{owner}-{name}.md"
                        self.assertIn(method, page.read_text(encoding="utf-8"))
        self.assertEqual(expected, covered)

    def test_manual_methods(self):
        manual = ROOT / "docs/reference/rust"
        source = "\n".join(p.read_text(encoding="utf-8")
                           for p in (ROOT / "rust/opendoors/src").glob("*.rs"))
        methods = {(owner, name) for owner, body in re.findall(
            r"^impl(?:<[^>]+>)? (\w+)(?:<[^>]+>)? \{(.*?)^\}", source, re.M | re.S)
                   for name in re.findall(r"^    pub (?:(?:const|async) )?fn (\w+)", body, re.M)}
        methods.update((name, "default_name") for name in re.findall(r"vocabulary!\((\w+)", source))
        nav = (ROOT / "mkdocs.yml").read_text(encoding="utf-8")
        for owner, name in sorted(methods):
            with self.subTest(owner=owner, name=name):
                page = manual / f"{owner}-{name}.md"
                self.assertIn(f"reference/rust/{page.name}", nav)
                text = page.read_text(encoding="utf-8")
                self.assertIn(f"{owner}::{name}", text)
                self.assertIn("## Example", text)

    def test_compiled_manual(self):
        from manual import check_rustdoc
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as work:
            root = Path(work)
            (root / "enum.Mode.html").write_text(
                '<section id="variant.Key"></section><section id="variant.Key.field.code"></section>'
                '<section id="associatedconstant.ALL"></section><section id="method.name"></section>'
                '<h2 id="trait-implementations"></h2><section id="method.clone"></section>',
                encoding="utf-8")
            (root / "type.Result.html").write_text('<section id="variant.Ok"></section>',
                                                    encoding="utf-8")
            pages = {"types.md": "## Mode\n| `Key` | Input |\n| `Mode::ALL` | All modes |\n"
                                 "| `Key.code: u8` | Byte |\n## Result\n", "Mode-name.md": ""}
            check_rustdoc(root, pages)
            with self.assertRaisesRegex(ValueError, "Mode::name"):
                check_rustdoc(root, {"types.md": pages["types.md"]})
            pages["types.md"] = pages["types.md"].replace("Key.code", "Key.value")
            with self.assertRaisesRegex(ValueError, "Mode::Key.code"):
                check_rustdoc(root, pages)

    def test_rustdoc_target_specific_methods(self):
        from manual import check_rustdoc
        from tempfile import TemporaryDirectory
        pages = {"types.md": "## Door\n## DoorBuilder\n", "Door-hangup.md": "",
                 "Door-notify_hangup.md": "", "DoorBuilder-host_managed_sighup.md": ""}
        with TemporaryDirectory() as work:
            root = Path(work)
            door = root / "struct.Door.html"
            door.write_text('<section id="method.hangup"></section>', encoding="utf-8")
            (root / "struct.DoorBuilder.html").touch()
            with patch.dict("os.environ", CARGO_BUILD_TARGET="x86_64-pc-windows-msvc"):
                check_rustdoc(root, pages)
                door.write_text("", encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "Door::hangup"):
                    check_rustdoc(root, pages)
            with patch.dict("os.environ", CARGO_BUILD_TARGET="x86_64-unknown-linux-gnu"):
                with self.assertRaisesRegex(ValueError, "Door::notify_hangup"):
                    check_rustdoc(root, pages)

    def test_manual_types(self):
        from manual import render
        pages = render()
        reference = pages["types.md"]
        for sample in ("User", "password", "CustomLine", "UserLastName", "SerialOptions",
                       "ConfigKeyword", "ALL", "MouseAction", "horizontal", "ChatDecision",
                       "HEADER_VERSION", "DISABLED", "Hook", "USAGE"):
            self.assertIn(sample, reference)
        self.assertIn("types.md#serialoptions", pages["DoorBuilder-serial.md"])
        for name, expected in pages.items():
            with self.subTest(name=name):
                actual = (ROOT / "docs/reference/rust" / name).read_text(encoding="utf-8")
                self.assertTrue(actual == expected, "Run python3 rust/tools/manual.py")

    def test_complete_audit(self):
        from audit import inventory
        rows = inventory()
        with TABLE.open() as stream:
            contract = {(r["kind"], r["name"]) for r in csv.DictReader(stream, delimiter="\t")}
        self.assertEqual(contract, {k for k in rows if k[0] not in {"struct-field", "enum-value"}})
        self.assertEqual(rows["compatibility-alias", "caller_credit"]["methods"],
                         rows["control-field", "user_net_credit"]["methods"])
        self.assertIn("Door::set_encoding", rows["control-field", "od_cp437_to_utf8_out"]["methods"])
        self.assertIn("Bitmap::wait", rows["struct-field", "tODBitmapEvent.data.mouse"]["methods"])
        self.assertIn("static", rows["personality-global", "szStatusText"]["scope"])
        self.assertIn("Door::read_byte_event", rows["constant", "GETIN_NORMAL"]["methods"])
        self.assertIn("DoorBuilder::config_file", rows["compatibility-alias", "od_init_with_config"]["methods"])
        self.assertIn("ChatControl::end", rows["control-field", "od_chat_active"]["methods"])
        self.assertIn("Door::edit_multiline_with", rows["struct-field", "tODEditOptions.pfBufferRealloc"]["methods"])

    def test_callback_types(self):
        for platform in ("unix", "windows"):
            source = (SYS / "src" / f"{platform}.rs").read_text()
            for name, parameter in (("OD_COMPONENT", ""), ("OD_PERSONALITY_PROC", "arg1: BYTE")):
                with self.subTest(platform=platform, name=name):
                    declaration = f'pub type {name} = ::std::option::Option<unsafe extern "C" fn({parameter})>;'
                    self.assertIn(declaration, source.splitlines(), f"{platform} lacks {name}")

    def test_targets(self):
        for platform in ("unix", "windows"):
            with self.subTest(platform=platform):
                _, rust = probe_sources(platform)
                source = (SYS / "src" / f"{platform}.rs").read_text()
                self.assertIn("pub static mut od_control: tODControl;", source)
                self.assertIn("pub od_before_exit:", source)
                self.assertIn("offset_of!(tODControl, od_hot_function)", rust)
                self.assertIn("offset_of!(tODControl, user_account_credit)", rust)
                self.assertIn("offset_of!(tODBitmapEvent, data.mouse)", rust)
                self.assertRegex(source, r'extern "C" \{\s+pub fn od_printf\(')
                abi = "system" if platform == "windows" else "C"
                self.assertRegex(source, rf'extern "{abi}" \{{\s+pub fn od_init\(')
                if platform == "windows":
                    self.assertIn("pub fn od_parse_cmd_line_cons", source)
                    self.assertIn("#[repr(C, packed)]", source)
                for name in re.findall(r"std::hint::black_box\((\w+)", rust):
                    self.assertIn(f"pub fn {name}(", source)

    def test_probe_link_mode(self):
        with patch.dict("os.environ", {}, clear=True):
            self.assertTrue(static_link())
        with patch.dict("os.environ", {"OPENDOORS_PREFIX": "sdk"}, clear=True):
            self.assertFalse(static_link())
            for mode in ("static", "shared"):
                with patch.dict("os.environ", OPENDOORS_LINK=mode):
                    self.assertEqual(static_link(), mode == "static")

    def test_windows_static_personality(self):
        contract = json.loads(CONTRACT.read_text())["coverage"]
        functions = {row["name"] for row in contract if row["kind"] == "personality-function"}
        for row in contract:
            if row["kind"].startswith("personality-"):
                self.assertIn("windows", row["platforms"], row)
        entry = (SYS / "src/lib.rs").read_text()
        self.assertIn('#[cfg(all(windows, not(opendoors_windows_dll)))]\n'
                      'include!("windows_console.rs");', entry)
        source = (SYS / "src/windows_console.rs").read_text()
        self.assertEqual(set(re.findall(r"pub fn (\w+)\(", source)), functions)
        self.assertRegex(source, r'extern "C" \{\s+pub fn ODScrnPrintf\(')
        self.assertIn("pub static mut szStatusText: [::std::os::raw::c_char; 80usize];", source)
        for static in (False, True):
            c, rust = probe_sources("windows", static=static)
            for name in functions | {"szStatusText"}:
                with self.subTest(name=name, static=static):
                    self.assertEqual(name in rust, static)
                    self.assertEqual(name in c, static)

    def test_console_adapter(self):
        entry = (SYS / "src/lib.rs").read_text()
        code = (ROOT / "rust/opendoors/src/backend/v6/console.rs").read_text()
        self.assertIn("sys::CONSOLE_API", code)
        fields = dict(re.findall(r"    (\w+): (OD(?:Stat|Scrn)\w+),", entry))
        # Rust's counted output handles one byte, text and fmt::Display.
        equivalents = {"ODScrnDisplayChar", "ODScrnDisplayString", "ODScrnPrintf"}
        with TABLE.open() as stream:
            entries = {row["name"] for row in csv.DictReader(stream, delimiter="\t")
                       if row["kind"] == "personality-function" and row["layer"] == "adapter"}
        self.assertEqual(entries, set(fields.values()) | equivalents)
        for field in fields:
            self.assertIn(f"(api.{field})(", code)
        self.assertIn("addr_of_mut!(szStatusText)", entry)
        self.assertIn("*api.status", code)

    def test_windows_control_import(self):
        source = (SYS / "src/windows.rs").read_text()
        declaration = source.split("pub static mut od_control:", 1)[0]
        self.assertTrue(declaration.endswith(
            '#[cfg_attr(opendoors_windows_dll, link(name = "ODoorW", kind = "dylib"))]\n'
            'unsafe extern "C" {\n    '), "the DLL needs an imported data reference")


if __name__ == "__main__":
    unittest.main()
