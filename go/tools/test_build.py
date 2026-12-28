"""Build and execute a separate Go consumer without contacting a registry."""

import json
import os
import re
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
REPOSITORY = "github.com/RealDeuce/OpenDoors"
MODULE = REPOSITORY + "/v6"
VERSION = "v" + (ROOT / "VERSION").read_text().strip()
PACKAGE = MODULE + "/go/opendoors"
CONSUMER = '''package main

import (
    "fmt"
    "log"
    "github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func main() {
    cfg := opendoors.Config{Local: true, Silent: true}
    called := false
    err := cfg.Run(func(d *opendoors.Door) error {
        called = true
        return d.Poll()
    })
    if err != nil || !called {
        log.Fatal("session failed: ", err)
    }
    fmt.Println("returned from OpenDoors")
}
'''


class Build(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work = Path(tmp.name)
        self.app = self.work / "consumer"
        self.app.mkdir()
        self.exe = self.work / ("door.exe" if os.name == "nt" else "door")
        self.env = dict(os.environ, GOWORK="off", GOTOOLCHAIN="local",
                        GOPROXY="off", GOSUMDB="off", CGO_ENABLED="1")
        for name in ("BBSDEV_DRP", "OPENDOORS_TELNET_BINARY"):
            self.env.pop(name, None)
        (self.app / "main.go").write_text(CONSUMER)
        self.go("mod", "init", "example.org/consumer")
        self.go("mod", "edit", "-require", MODULE + "@" + VERSION,
                "-replace", MODULE + "=" + str(ROOT))

    def command(self, *args, expect_error=False, **kw):
        p = subprocess.run(args, cwd=self.app, env=self.env, timeout=180,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **kw)
        output = p.stdout.decode(errors="replace")
        self.assertEqual(p.returncode != 0, expect_error,
                         f"{args} returned {p.returncode}\n{output}")
        return output

    def go(self, *args, **kw):
        return self.command("go", *args, **kw)

    def build_and_run(self, *flags):
        self.go("build", *flags, "-o", str(self.exe), ".")
        self.assertIn("returned from OpenDoors", self.command(self.exe, input=b"\r"))

        if sys.platform.startswith(("freebsd", "linux")):
            deps = self.command("ldd", str(self.exe))
            self.assertEqual("libODoors.so.6.6" in deps, "opendoors_system" in flags, deps)
        elif sys.platform == "darwin":
            deps = self.command("otool", "-L", str(self.exe))
            self.assertEqual("libODoors.6.6.dylib" in deps, "opendoors_system" in flags, deps)

    @unittest.skipUnless(os.environ.get("GO_WINDOWS_SDKS"), "set GO_WINDOWS_SDKS for MinGW")
    def test_cross_windows(self):
        for arch, target in (("amd64", "x86_64"), ("386", "i686")):
            prefix = target + "-w64-mingw32-"
            sdk = Path(os.environ["GO_WINDOWS_SDKS"]) / target
            self.env.update(GOOS="windows", GOARCH=arch, CC=prefix + "gcc",
                            PKG_CONFIG_LIBDIR=str(sdk / "lib/pkgconfig"), PKG_CONFIG_PATH="")
            for tag in ("opendoors_system", ""):
                with self.subTest(target=target, tag=tag):
                    self.go("build", "-tags", tag, "-o", str(self.exe), ".")
                    dump = self.command(prefix + "objdump", "-p", str(self.exe))
                    if tag:
                        self.assertIn("odoors66.dll", dump.lower())
                        symbol = "od_control_get" + ("@0" if arch == "386" else "")
                        self.assertIn(symbol, dump)
                        symbols = self.command(prefix + "objdump", "-p",
                                               str(sdk / "bin/ODoors66.dll"))
                        self.assertIn(symbol, symbols)
                    else:
                        self.assertNotIn("odoors66.dll", dump.lower())
                        self.assertTrue("&Door".encode("utf-16-le") in self.exe.read_bytes(),
                                        "missing OpenDoors menu")
            # Switching only the SDK path would allow a cached successful link.
            other = "i686" if target == "x86_64" else "x86_64"
            self.env.update(PKG_CONFIG_LIBDIR=str(sdk.parent / other / "lib/pkgconfig"),
                            CGO_CFLAGS="-DWRONG_TARGET")
            error = self.go("build", "-tags", "opendoors_system", ".", expect_error=True)
            self.assertIn("ODoorW", error)
            self.env.pop("CGO_CFLAGS")

    def test_native_exit(self):
        shutil.copyfile(ROOT / "go/tools/testdata/lifecycle/main.go", self.app / "main.go")
        shutil.copyfile(ROOT / "include/OpenDoor.h", self.app / "OpenDoor.h")
        for tag in ("", "opendoors_system"):
            self.env["CGO_CFLAGS"] = ("-DOD_WIN32_STATIC" if not tag else "-O2")
            self.go("build", "-tags", tag, "-o", str(self.exe), ".")
            for scenario in ("automatic", "both", "panic", "scope", "notifications", "release"):
                with self.subTest(tag=tag, scenario=scenario):
                    self.assertIn("closed once", self.command(self.exe, scenario, input=b"\r"))

    def test_candidate_packages(self):
        # A concurrent SDK build may create or remove transient Go sources.
        # Exercise the candidate's package discovery in a disposable module.
        shutil.copyfile(ROOT / "go.mod", self.app / "go.mod")
        (self.app / "main.go").write_text("package sources\n")
        for path in ("build/tmp/generated", "go/opendoors"):
            directory = self.app / path
            directory.mkdir(parents=True)
            (directory / "sample.go").write_text("package sample\n")
        self.assertCountEqual(self.go("list", "./...").splitlines(), [MODULE, PACKAGE])

    def test_local_display(self):
        package = PACKAGE + "/internal/native"
        for target in ("linux", "freebsd", "darwin", "windows"):
            with self.subTest(target=target):
                self.env.update(GOOS=target, GOARCH="amd64")
                files = self.go("list", "-tags", "opendoors_local_display", "-f",
                                '{{join .CFiles " "}}', package).split()
                self.assertIn("ODDisplayConsole.c", files)
                self.assertEqual("ODUnixDisplay.c" in files, target != "windows")
                self.assertEqual("console_x11.c" in files, target in ("linux", "freebsd"))
                self.assertEqual("console_gdi.c" in files, target == "windows")
                system = self.go("list", "-tags", "opendoors_local_display,opendoors_system",
                                 "-f", '{{join .CFiles " "}}', package).split()
                self.assertNotIn("ODDisplayConsole.c", system)

    def test_manifest(self):
        manifest = (ROOT / "src/CMakeLists.txt").read_text()
        common = re.search(r"set\(OPENDOORS_SOURCES([^)]+)", manifest)[1].split()
        windows = re.search(r"if\(WIN32\)\s+list\(APPEND OPENDOORS_SOURCES([^)]+)",
                            manifest)[1].split()
        for target in ("linux", "freebsd", "darwin", "windows"):
            self.env.update(GOOS=target, GOARCH="amd64")
            package = PACKAGE + "/internal/native"
            for tag in ("", "opendoors_system"):
                with self.subTest(target=target, tag=tag):
                    files = self.go("list", "-tags", tag, "-f",
                                    '{{join .CFiles " "}}', package).split()
                    expected = ["bridge.c"]
                    if not tag:
                        expected.extend(common)
                        if target == "windows":
                            expected.extend(f for f in windows if f.endswith(".c"))
                    self.assertCountEqual(files, expected)
        native = ROOT / "go/opendoors/internal/native"
        for name in common + [f for f in windows if f.endswith(".c")]:
            self.assertIn(f'#include "../../../../src/{name}"', (native / name).read_text())

    def test_archive_and_vendor(self):
        # Use only a local proxy and an empty module cache. Stage from the
        # working tree so a new binding can be tested before its first commit.
        proxy = self.work / "proxy"
        key = re.sub("[A-Z]", lambda m: "!" + m[0].lower(), MODULE)
        index = proxy / key / "@v"
        index.mkdir(parents=True)
        (index / "list").write_text(VERSION + "\n")
        (index / (VERSION + ".info")).write_text(
            json.dumps({"Version": VERSION, "Time": "2026-01-01T00:00:00Z"}))
        shutil.copyfile(ROOT / "go.mod", index / (VERSION + ".mod"))
        paths = subprocess.check_output(
            ["git", "ls-files", "-z", "--cached"], cwd=ROOT).decode().split("\0")
        paths += subprocess.check_output(
            ["git", "ls-files", "-z", "--others", "--exclude-standard", "--",
             "go", "go.mod", "sources.go", "tools/local-display/bundled"], cwd=ROOT).decode().split("\0")
        with zipfile.ZipFile(index / (VERSION + ".zip"), "w", zipfile.ZIP_DEFLATED) as archive:
            for name in paths:
                path = ROOT / name
                if path.is_file() and not path.is_symlink():
                    archive.write(path, MODULE + "@" + VERSION + "/" + name)
        self.env.update(GOPROXY=proxy.as_uri(), GOMODCACHE=str(self.work / "modules"),
                        GOPRIVATE="", GONOPROXY="none")
        self.go("mod", "edit", "-dropreplace", MODULE, "-require", MODULE + "@" + VERSION)
        self.go("mod", "download", MODULE)
        self.build_and_run("-mod=readonly")
        self.build_and_run("-mod=readonly", "-tags", "opendoors_system")
        self.go("mod", "vendor")
        self.env.update(GOPROXY="off", GOMODCACHE=str(self.work / "empty"))
        self.build_and_run("-mod=vendor", "-tags", "opendoors_system")
        self.build_and_run("-mod=vendor")
        self.build_and_run("-mod=vendor", "-tags", "opendoors_local_display")
        # Exercise the vendored dependency graph with a warm cache.
        tree = self.app / "vendor" / MODULE
        for arch in ("386", "amd64"):
            resource = Path(f"go/opendoors/internal/resources/odres_windows_{arch}.syso")
            self.assertEqual((tree / resource).read_bytes(), (ROOT / resource).read_bytes())
        for name in ("include/OpenDoor.h", "src/ODGen.h", "src/ODCore.c"):
            with self.subTest(name=name):
                path = tree / name
                data = path.read_bytes()
                self.assertNotIn(data, self.exe.read_bytes(), f"retained {name} at runtime")
                path.write_bytes(b"#error changed_native_input\n" + data)
                try:
                    error = self.go("build", "-mod=vendor", ".", expect_error=True)
                    self.assertIn("changed_native_input", error)
                finally:
                    path.write_bytes(data)

    def test_sdk_rejections(self):
        # A unique compiler flag per fixture avoids reusing cgo objects
        # after switching external SDKs.
        sdk_env = self.env.copy()
        self.env.update(PKG_CONFIG_LIBDIR=str(self.work), PKG_CONFIG_PATH="",
                        CGO_CFLAGS="-DNO_SDK")
        args = ("build", "-tags", "opendoors_system", ".")
        self.assertIn("opendoors-shared", self.go(*args, expect_error=True))
        self.env = sdk_env
        header = (ROOT / "include/OpenDoor.h").read_bytes()
        for source, replacement, diagnostic in [
            (re.search(rb"(?m)^#define OD_VERSION (0x[0-9A-F]+)", header)[1], b"0x650", "OD_VERSION"),
            (b"char          info_path[60]", b"char          info_path[61]", "layout"),
            (b"od_send(", b"old_send(", "od_send"),
            (b"od_get_telnet_binary(", b"old_get_telnet_binary(", "od_get_telnet_binary"),
        ]:
            with self.subTest(diagnostic=diagnostic):
                self.assertIn(source, header)
                (self.work / "OpenDoor.h").write_bytes(header.replace(source, replacement))
                self.env["CGO_CPPFLAGS"] = f"-I{self.work} -DCASE_{diagnostic}"
                error = self.go(*args, expect_error=True)
                self.assertIn(diagnostic, error)

    @unittest.skipIf(os.name == "nt", "POSIX stdio transport")
    def test_external_hello(self):
        shutil.copyfile(ROOT / "go/examples/hello/main.go", self.app / "main.go")
        self.env.pop("OPENDOORS_LOCAL_DISPLAY", None)
        for tag in ("", "opendoors_system"):
            self.go("build", "-tags", tag, "-o", str(self.exe), ".")
            text = self.command(self.exe, "--local", "--silent", input=b"x")
            self.assertIn("Hello world! This is a very simple OpenDoors program.", text)
            self.assertIn("Press any key", text)

    def test_bundled(self):
        self.env["PKG_CONFIG"] = "no-pkg-config-for-bundled-build"
        self.build_and_run()

    def test_shared(self):
        self.build_and_run("-tags", "opendoors_system")


if __name__ == "__main__":
    unittest.main()
