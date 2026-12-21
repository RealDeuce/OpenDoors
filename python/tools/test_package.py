"""Check the exact contents of the staged source release."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[2]


class Stage(unittest.TestCase):
    def test_hello_documentation(self):
        script = (ROOT / "python/examples/hello.py").read_text().strip()
        for doc in ("python/README.md", "docs/guides/python.md",
                    "docs/development/python-implementation-plan.md"):
            self.assertIn(script, (ROOT / doc).read_text(encoding="utf-8"), doc)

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
                        "py/opendoors/py.typed", "examples/hello.py"):
                self.assertEqual((path/src).read_bytes(), (ROOT/"python"/src).read_bytes())
            self.assertFalse((path/"target").exists())
            self.assertEqual((path/"LICENSE").read_bytes(), (ROOT/"LICENSE").read_bytes())


if __name__ == "__main__":
    unittest.main()
