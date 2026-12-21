"""Exercise Cargo discovery from a fresh copy of an installed SDK."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class Discovery(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.work = Path(self.temp.name)
        self.prefix = self.work / "test sdk"
        shutil.copytree(os.environ["OPENDOORS_PREFIX"], self.prefix, symlinks=True)
        self.env = dict(os.environ, OPENDOORS_PREFIX=str(self.prefix),
                        CARGO_TARGET_DIR=str(self.work / "target"),
                        OPENDOORS_LINK="shared")

    def check_build(self, error=None):
        result = subprocess.run(
            ["cargo", "check", "--offline", "--locked", "-p", "opendoors-sys"],
            cwd=ROOT, env=self.env, capture_output=True, text=True, timeout=60)
        if error:
            self.assertNotEqual(result.returncode, 0, f"accepted invalid SDK ({error})")
            self.assertIn(error, result.stderr)
        else:
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_abi_change(self):
        self.check_build()
        header = self.prefix / "include/OpenDoor.h"
        header.write_bytes(header.read_bytes().replace(b"0x630", b"0x640"))
        self.check_build("OD_VERSION")

    def test_missing_library(self):
        self.check_build()
        for path in (self.prefix / "lib").iterdir():
            if path.is_file() or path.is_symlink():
                path.unlink()
        self.check_build("missing library")

    def test_mixed_sdk(self):
        # Moving a package must never silently select another installation.
        pc = self.prefix / "lib/pkgconfig/opendoors-shared.pc"
        pc.write_text(pc.read_text().replace(
            "includedir=${prefix}", "includedir=" + os.environ["OPENDOORS_PREFIX"]))
        self.check_build("outside OPENDOORS_PREFIX")

    def test_mixed_patch_versions(self):
        pc = self.prefix / "lib/pkgconfig/opendoors-shared.pc"
        pc.write_text(pc.read_text().replace("Version: 6.3.0", "Version: 6.3.1"))
        self.check_build("header and metadata versions differ")

    def test_stale_header(self):
        header = self.prefix / "include/OpenDoor.h"
        original = header.read_bytes()
        for name in (b"od_send", b"od_get_telnet_binary"):
            header.write_bytes(original.replace(name + b"(", b"old_api("))
            self.check_build("missing declaration " + name.decode())

    def test_stale_archive(self):
        self.env["OPENDOORS_LINK"] = "static"
        if os.name != "nt":
            # A second valid library on the search path must not hide a
            # broken archive in the explicitly selected SDK.
            other_lib = Path(os.environ["OPENDOORS_PREFIX"]) / "lib"
            self.env["CARGO_ENCODED_RUSTFLAGS"] = f"-Lnative={other_lib}"
        self.check_build()
        files = [p for p in (self.prefix / "lib").iterdir()
                 if p.name in ("libODoors.a", "ODoors-static.lib", "libODoors-static.a",
                               "ODoors-static-mt.lib")]
        self.assertTrue(files)
        for path in files:
            path.write_bytes(b"!<arch>\n")
        self.check_build("cannot link required OpenDoors transport symbols")

    def test_wrong_architecture(self):
        import re
        cmake = self.prefix / "lib/cmake/OpenDoors/OpenDoorsConfigVersion.cmake"
        contents = cmake.read_text()
        # The Python host can be 64-bit while both compilers target Win32.
        match = re.search(r'CMAKE_SIZEOF_VOID_P STREQUAL "([48])"', contents)
        self.assertIsNotNone(match)
        opposite = 12 - int(match[1])
        cmake.write_text(contents.replace(match[0], f'CMAKE_SIZEOF_VOID_P STREQUAL "{opposite}"'))
        self.check_build("pointer width")

    def test_bad_mode(self):
        self.env["OPENDOORS_LINK"] = "sometimes"
        self.check_build("OPENDOORS_LINK")

    def test_missing_prefix(self):
        self.env["OPENDOORS_PREFIX"] = str(self.work / "absent")
        self.check_build("OPENDOORS_PREFIX")

    @unittest.skipIf(os.name == "nt", "Windows uses an explicit SDK prefix")
    def test_pkg_config(self):
        self.env.pop("OPENDOORS_PREFIX")
        self.env["PKG_CONFIG_LIBDIR"] = str(self.prefix / "lib/pkgconfig")
        self.env["PKG_CONFIG_PATH"] = ""
        self.check_build()
        self.env["OPENDOORS_LINK"] = "static"
        self.check_build()


if __name__ == "__main__":
    unittest.main()
