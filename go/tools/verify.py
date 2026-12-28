"""Run the unpublished module's checks with installed tools and offline inputs."""

import argparse
import json
import os
from pathlib import Path
import platform
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "go/tools"


def run(*args, capture=False, **settings):
    print("+", *args, flush=True)
    result = subprocess.run(args, check=True, cwd=ROOT, text=True, timeout=1200,
                            stdout=subprocess.PIPE if capture else None,
                            env={**os.environ, **settings})
    return result.stdout.strip() if capture else None


def check_race_output(output):
    # A sanitizer can terminate before main with a zero exit code. Require
    # test-level evidence, since a package-level "pass" can be misleading.
    events = [json.loads(line) for line in output.splitlines()]
    if not any(e.get("Test") == "TestEntryGuard" and e["Action"] == "pass" for e in events):
        raise SystemExit("Race detector did not execute TestEntryGuard")


def sdk(work, target=None):
    prefix = work / (target or "sdk")
    build = work / ((target or "native") + "-build")
    args = ["-DCMAKE_INSTALL_LIBDIR=lib", f"-DCMAKE_INSTALL_PREFIX={prefix}",
            "-DOPENDOORS_BUILD_LOCAL_DISPLAY=OFF", "-DBUILD_TESTING=OFF"]
    if target:
        args.extend(["-DCMAKE_SYSTEM_NAME=Windows", "-DOPENDOORS_BUILD_STATIC=OFF",
                     "-DOPENDOORS_BUILD_EXAMPLES=OFF",
                     f"-DCMAKE_C_COMPILER={target}-w64-mingw32-gcc",
                     f"-DCMAKE_RC_COMPILER={target}-w64-mingw32-windres"])
    else:
        args.append("-DOPENDOORS_BUILD_EXAMPLES=ON")
    run("cmake", "-S", ".", "-B", build, "-G", "Ninja", *args)
    run("cmake", "--build", build, "--target", "install", "--parallel", "4")
    if target:
        return
    loader = {"darwin": "DYLD_LIBRARY_PATH", "win32": "PATH"}.get(sys.platform, "LD_LIBRARY_PATH")
    directory = prefix / ("bin" if os.name == "nt" else "lib")
    os.environ[loader] = os.pathsep.join(filter(None, (str(directory), os.getenv(loader))))
    os.environ.update(PKG_CONFIG_LIBDIR=str(prefix / "lib/pkgconfig"), PKG_CONFIG_PATH="",
                      GO_C_VOTE=str(build / "bin" / ("ex_vote.exe" if os.name == "nt" else "ex_vote")))


def verify(work, options):
    os.environ.update(GOWORK="off", GOENV="off", GOTOOLCHAIN="local", GOPROXY="off",
                      GOSUMDB="off", CGO_ENABLED="1", GOFLAGS="", PYTHONDONTWRITEBYTECODE="1",
                      GOCACHE=str(work / "cache"), GOPATH=str(work / "path"),
                      GOMODCACHE=str(work / "mods"), TMPDIR=str(work), TEMP=str(work), TMP=str(work))
    for name in ("GO_WINDOWS_SDKS", "GO_RUST_EXAMPLES", "BBSDEV_DRP", "OPENDOORS_TELNET_BINARY",
                 "OPENDOORS_LOCAL_DISPLAY", "TASK", "SBBSNNUM"):
        os.environ.pop(name, None)
    print(platform.platform(), flush=True)
    run("go", "version")
    run("go", "env", "GOOS", "GOARCH", "CC")
    cc = run("go", "env", "CC", capture=True)
    os.environ["CC"] = cc
    run(cc, "--version")
    changed = run("gofmt", "-l", "sources.go", "go", capture=True)
    if changed:
        raise SystemExit(f"Run gofmt on\n{changed}")
    run(sys.executable, TOOLS / "display.py", "--check")
    run(sys.executable, TOOLS / "check_contract.py")
    run(sys.executable, TOOLS / "test_versions.py", "-v")
    sdk(work)
    if options.rust:
        run("cargo", "build", "--manifest-path", "rust/Cargo.toml", "--offline",
            "--locked", "--examples", "-p", "opendoors", "--target-dir", work / "rust")
        os.environ["GO_RUST_EXAMPLES"] = str(work / "rust/debug/examples")
    if options.cross_windows:
        run(sys.executable, TOOLS / "resources.py", "--check")
        for target in ("i686", "x86_64"):
            sdk(work, target)
        os.environ["GO_WINDOWS_SDKS"] = str(work)
    run(sys.executable, TOOLS / "test_build.py", "-v")
    for tag in ("", "opendoors_system"):
        flags = ["-tags", tag] if tag else []
        run("go", "vet", *flags, "./...")
        run("go", "test", "-count=1", *flags, "./...")
        run("go", "test", "-count=1", *flags, "./go/...", GOEXPERIMENT="cgocheck2")
        if sys.platform.startswith("linux") or options.race:
            probe = run("go", "test", "-count=1", "-race", "-json", *flags,
                        "./go/opendoors", "-run", "^TestEntryGuard$", capture=True)
            check_race_output(probe)
            run("go", "test", "-count=1", "-race", *flags, "./go/...", GORACE="atexit_sleep_ms=0")
        run(sys.executable, TOOLS / "test_examples.py", "-v", GO_EXAMPLE_TAGS=tag)
    for tool in ("inventory.py", "check.py"):
        run(sys.executable, ROOT / "unit/tools" / tool, *(["--check"] if tool == "inventory.py" else []))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rust", action="store_true", help="also build Rust peers from the local Cargo cache")
    parser.add_argument("--cross-windows", action="store_true", help="also check both MinGW toolchains")
    parser.add_argument("--race", action="store_true", help="enable the race detector outside Linux")
    args = parser.parse_args()
    # An underscored directory keeps generated Go sources out of ./...
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=build, prefix="_go-") as tmp:
        verify(Path(tmp).resolve(), args)
