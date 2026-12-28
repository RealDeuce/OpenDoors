"""Verify default and explicit native selection without relying on a system SDK."""
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

RUST = Path(__file__).resolve().parents[1]
ROOT = RUST.parent
SYS = RUST / "opendoors-sys"


def clean_env(work):
    env = dict(os.environ, CARGO_NET_OFFLINE="true", CARGO_TARGET_DIR=str(work / "target"),
               PKG_CONFIG_PATH="", PKG_CONFIG_LIBDIR=str(work / "empty"))
    for key in list(env):
        if key.startswith("OPENDOORS_") or key in ("BBSDEV_DRP", "DYLD_LIBRARY_PATH",
                                                   "LD_LIBRARY_PATH"):
            del env[key]
    return env


class Bundled(unittest.TestCase):
    def test_metadata(self):
        metadata = json.loads(subprocess.check_output(
            ["cargo", "metadata", "--offline", "--no-deps", "--format-version", "1"], cwd=RUST))
        for package in metadata["packages"]:
            with self.subTest(name=package["name"]):
                self.assertEqual(package["features"].get("default"), ["bundled"])
                self.assertTrue(package["rust_version"])
                self.assertIn("bbs", package["keywords"])
                self.assertIn("command-line-interface", package["categories"])
                self.assertTrue(package["documentation"].startswith("https://docs.rs/"))
                self.assertEqual(package["metadata"]["docs"]["rs"]["targets"],
                                 ["x86_64-unknown-linux-gnu"])

    def test_local_display(self):
        metadata = json.loads(subprocess.check_output(
            ["cargo", "metadata", "--offline", "--no-deps", "--format-version", "1"], cwd=RUST))
        features = {p["name"]: p["features"] for p in metadata["packages"]}
        self.assertIn("bundled", features["opendoors-sys"].get("local-display", []))
        self.assertIn("opendoors-sys/local-display", features["opendoors"].get("local-display", []))

    def test_native_inputs(self):
        cmake = (ROOT / "src/CMakeLists.txt").read_text()
        common = re.search(r"set\(OPENDOORS_SOURCES([^)]+)\)", cmake)[1].split()
        windows = re.search(r"if\(WIN32\)\s+list\(APPEND OPENDOORS_SOURCES([^)]+)", cmake)[1].split()
        libraries = re.search(r"target_link_libraries\(\$\{target\} PRIVATE\s+([^)]+)", cmake)[1]
        build = (SYS / "bundled.rs").read_text()
        for key, expected in (("COMMON", common), ("WINDOWS", windows),
                              ("WINDOWS_LIBS", libraries.split())):
            with self.subTest(key=key):
                match = re.search(rf'const {key}: &str =\s*"([^"]+)";', build)
                self.assertIsNotNone(match)
                self.assertEqual(match[1].split(), expected)
        for name in ("HAS_INTTYPES_H", "OPENDOORS_HAVE_VSNPRINTF", "OD_WIN32_STATIC", "__unix__"):
            self.assertIn(name, cmake)
            self.assertIn(name, build)

    def test_ci(self):
        workflow = (ROOT / ".github/workflows/rust.yml").read_text()
        self.assertEqual(workflow.count("cargo fetch --locked --manifest-path rust/Cargo.toml"), 3)
        self.assertEqual(workflow.count("CARGO_NET_OFFLINE: 'false'"), 3)
        self.assertIn("CARGO_NET_OFFLINE: 'true'", workflow)
        self.assertIn("inputs.freebsd", workflow)
        self.assertIn("github.event_name == 'workflow_dispatch'", workflow)
        self.assertNotIn("cargo publish", workflow)

    def test_msrv_ci(self):
        workflow = ROOT / ".github/workflows/rust-msrv.yml"
        self.assertTrue(workflow.is_file(), "missing Linux MSRV workflow")
        checks, discovery = workflow.read_text().split("\n  discover:\n")
        for project in ("rust", "python"):
            self.assertIn(f"'{project}/**'", checks)
            self.assertIn(f"working-directory: {project}", discovery)
        self.assertIn("rust_version", checks)
        self.assertNotIn("--ignore-rust-version", checks)
        self.assertNotIn("cargo msrv find", checks)
        self.assertIn("if: github.event_name == 'workflow_dispatch'", discovery)
        self.assertIn("cargo msrv find", discovery)
        self.assertIn("--ignore-rust-version", discovery)
        for section in (checks, discovery):
            self.assertIn("libx11-dev", section)
            for option in ("--locked", "--all-features", "--all-targets"):
                self.assertIn(option, section)

    def test_linux_display_ci(self):
        for name in ("rust", "go", "python"):
            with self.subTest(workflow=name):
                workflow = (ROOT / f".github/workflows/{name}.yml").read_text()
                self.assertIn("libx11-dev", workflow)
                if name == "python":
                    self.assertIn("xvfb xauth", workflow)
                    for extension in ("xrender", "xrandr", "xinerama"):
                        self.assertIn(f"lib{extension}-dev", workflow)

    def test_selection(self):
        with tempfile.TemporaryDirectory() as temp:
            work = Path(temp)
            env = clean_env(work)

            def check(args, error=None):
                result = subprocess.run(["cargo", *args.split(), "--offline", "--locked"],
                                        cwd=RUST, env=env, capture_output=True, text=True,
                                        errors="replace", timeout=180)
                if error:
                    self.assertNotEqual(result.returncode, 0, result.stderr)
                    self.assertIn(error, result.stderr)
                else:
                    self.assertEqual(result.returncode, 0, result.stderr)

            diagnostic = "OPENDOORS_PREFIX"
            check("test -p opendoors --test portable")
            check("test -p opendoors-sys --test local")
            for package in ("opendoors", "opendoors-sys"):
                check(f"check -p {package} --no-default-features", diagnostic)
            env["OPENDOORS_LINK"] = "shared"
            check("check -p opendoors", diagnostic)
            env["OPENDOORS_PREFIX"] = str(work / "missing")
            check("check -p opendoors", "OPENDOORS_PREFIX")


if __name__ == "__main__":
    unittest.main()
