"""Check the exact contents of the staged source release."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest

ROOT = Path(__file__).resolve().parents[2]


class Stage(unittest.TestCase):
    def test_hello_documentation(self):
        script = (ROOT / "python/examples/hello.py").read_text().strip()
        for doc in ("python/README.md", "docs/guides/python.md"):
            self.assertIn(script, (ROOT / doc).read_text(encoding="utf-8"), doc)

    def test_local_display(self):
        manifest = tomllib.loads((ROOT/"python/Cargo.toml").read_text())
        self.assertIn("opendoors/local-display", manifest.get("features", {}).get("local-display", []))

    def test_candidate_windows(self):
        # Both the first wheel and the source-archive rebuild must include the display.
        import verify
        self.assertIn("local-display", verify.WHEEL_FEATURES)

    def test_stage(self):
        with TemporaryDirectory() as work:
            path = Path(work) / "stage"
            subprocess.run([sys.executable, ROOT/"python/tools/stage.py", path], check=True)
            self.assertIn('path = "rust/opendoors"', (path/"Cargo.toml").read_text())
            for src in ("src/ODCore.c", "include/OpenDoor.h", "src/ODRes.rc",
                        "third_party/trio/README", "VERSION"):
                self.assertEqual((path/"rust/opendoors-sys/native"/src).read_bytes(),
                                 (ROOT/src).read_bytes())
            for src in ("Cargo.lock", "src/lib.rs", "py/opendoors/_native.pyi",
                        "py/opendoors/testing.py", "py/opendoors/py.typed", "examples/hello.py"):
                self.assertEqual((path/src).read_bytes(), (ROOT/"python"/src).read_bytes())
            self.assertFalse((path/"target").exists())
            self.assertEqual((path/"LICENSE").read_bytes(), (ROOT/"LICENSE").read_bytes())
            project = tomllib.loads((path/"pyproject.toml").read_text())["project"]
            for notice in ("LICENSE", "TRIO-NOTICE", "RUST-NOTICES", "SYNCTERM-LICENSE", "UNICODE-LICENSE"):
                self.assertIn(notice, project["license-files"])
                self.assertTrue((path/notice).is_file())
            rust = (path/"RUST-NOTICES").read_text(encoding="utf-8")
            locked = tomllib.loads((path/"Cargo.lock").read_text())["package"]
            for crate in locked:
                if crate["name"] in ("pyo3", "pyo3-ffi", "libc", "once_cell", "portable-atomic"):
                    self.assertIn(f"{crate['name']} {crate['version']}", rust)
            for text in ("PyO3 Project and Contributors",
                         "The Rust Project Developers", "Permission is hereby granted",
                         "UNICODE LICENSE V3"):
                self.assertIn(text, rust)


if __name__ == "__main__":
    unittest.main()
