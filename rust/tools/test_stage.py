"""Keep release inputs complete, deterministic and separate from the repository."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

RUST = Path(__file__).resolve().parents[1]
ROOT = RUST.parent


class Release(unittest.TestCase):
    def test_stage(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            dest = work / "release"
            command = [sys.executable, RUST / "tools/stage.py", dest]
            subprocess.run(command, check=True)
            bundled = dest / "opendoors-sys/native"
            for item in ("VERSION", "src/ODLog.c", "include/OpenDoor.h", "include/ODStat.h",
                         "src/ODConsole.c",
                         "src/ODRes.rc", "src/ODApp.ico", "src/ODInfo.ico", "src/Toolbar.bmp",
                         "third_party/trio/README", "third_party/trio/trio.c"):
                self.assertEqual((bundled / item).read_bytes(), (ROOT / item).read_bytes())
            for item in ("opendoors/Cargo.toml", "Cargo.lock", "Cargo.toml",
                         "opendoors/examples/hello.rs", "opendoors-sys/bundled.rs",
                         "opendoors-sys/src/windows_console.rs"):
                self.assertEqual((dest / item).read_bytes(), (RUST / item).read_bytes())
            for item in ("src/ODDisplayConsole.c", "src/ODUnixDisplay.c",
                         "third_party/st_console/src/console/console.c",
                         "third_party/st_console/LICENSE",
                         "third_party/st_console/src/text/unicode_text/LICENSE.UNICODE"):
                self.assertEqual((bundled / item).read_bytes(), (ROOT / item).read_bytes())
            self.assertFalse((dest / "target").exists())
            result = subprocess.run(command, capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(b"exists", result.stderr)
            second = work / "repeat"
            subprocess.run([*command[:-1], second], check=True)

            def snapshot(directory):
                return {p.relative_to(directory): p.read_bytes() for p in directory.rglob("*")
                        if p.is_file()}

            self.assertEqual(snapshot(dest), snapshot(second))


if __name__ == "__main__":
    unittest.main()
