"""Build standalone consumers of the checkout, using only locally available tools."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PROBES = HERE / "testdata"


def build(work, *, x11=False, bundled=False):
    env = dict(os.environ, CARGO_NET_OFFLINE="true", GOTOOLCHAIN="local", GOPROXY="off",
               GOWORK="off", GOCACHE=str(work / "go-cache"), PYO3_PYTHON=sys.executable,
               CARGO_TARGET_DIR=str(work / "cargo"))

    # C and C++ always use the native build. Other clients can bundle their windows.
    prefix = work / "install"
    if x11 and not bundled:
        env.update(OPENDOORS_PREFIX=str(prefix), OPENDOORS_LINK="shared",
                   PKG_CONFIG_PATH=str(prefix / "lib/pkgconfig"))
    else:
        for key in ("OPENDOORS_PREFIX", "OPENDOORS_LINK"):
            env.pop(key, None)
    if x11:
        paths = [str(prefix / "lib"), os.environ.get("LD_LIBRARY_PATH")]
        os.environ["LD_LIBRARY_PATH"] = os.pathsep.join(p for p in paths if p)

    def run(*args, **kwargs):
        return subprocess.run(args, check=True, cwd=ROOT, env=env, **kwargs)

    sdk = work / "sdk"
    display = ["-DST_CONSOLE_X11=ON", "-DST_CONSOLE_WAYLAND=OFF", "-DST_CONSOLE_SDL=OFF"] if x11 else []
    run("cmake", "-S", ".", "-B", sdk, *display, "-DBUILD_TESTING=OFF",
        "-DOPENDOORS_BUILD_EXAMPLES=OFF", f"-DCMAKE_INSTALL_PREFIX={prefix}",
        "-DSYNCTERM_DEPENDENCY_DOWNLOADS=OFF", "-DCMAKE_INSTALL_LIBDIR=lib",
        f"-DOPENDOORS_BUILD_SHARED={int(x11)}", f"-DOPENDOORS_BUILD_LOCAL_DISPLAY={int(x11)}")
    run("cmake", "--build", sdk, "--parallel", "4")
    if x11:
        run("cmake", "--install", sdk)
        libraries = ["-L" + str(prefix / "lib"), "-lODoors"]
    else:
        library, = sdk.rglob("libODoors.a")
        libraries = [library]
    for lang, compiler, standard in [("c", "cc", "c99"), ("cpp", "c++", "c++20")]:
        run(compiler, "-std=" + standard, "-Iinclude", PROBES / ("door." + lang),
            *libraries, "-pthread", "-o", work / lang)

        example = "examples/ex_hello.c" if lang == "c" else "cpp/examples/hello.cpp"
        run(compiler, "-std=" + standard, "-Iinclude", example,
            *libraries, "-pthread", "-o", work / ("hello-" + lang))

    tag = "opendoors_local_display" if bundled else "opendoors_system"
    tags = ["-tags", tag] if x11 else []
    run("go", "build", *tags, "-o", work / "go-door", PROBES / "door.go")
    run("go", "build", *tags, "-o", work / "hello-go", "./go/examples/hello")
    # Ask Cargo for actual artifact paths, including the Rust library used by Python.
    features = ["--features", "local-display"] if bundled else []
    result = run("cargo", "build", *features, "--offline", "--locked", "--manifest-path",
                 "python/Cargo.toml", "--message-format=json-render-diagnostics",
                 stdout=subprocess.PIPE)
    artifacts = {item["target"]["name"]: Path(item["filenames"][0])
                 for item in map(json.loads, result.stdout.splitlines())
                 if item["reason"] == "compiler-artifact"}
    rust = artifacts["opendoors"]
    native = ["-L", f"native={prefix / 'lib'}"] if x11 and not bundled else []
    run("rustc", "--edition=2021", *native, "--extern", f"opendoors={rust}",
        "-L", f"dependency={artifacts['opendoors_sys'].parent}", PROBES / "door.rs", "-o", work / "rust")
    env["CARGO_PKG_VERSION"] = (ROOT / "VERSION").read_text().strip()
    run("rustc", "--edition=2021", *native, "--extern", f"opendoors={rust}",
        "-L", f"dependency={artifacts['opendoors_sys'].parent}", "rust/opendoors/examples/hello.rs",
        "-o", work / "hello-rust")
    shutil.copyfile(ROOT / "python/examples/hello.py", work / "hello.py")
    shutil.copyfile(PROBES / "caller.py", work / "caller.py")
    package = work / "opendoors"
    shutil.copytree(ROOT / "python/py/opendoors", package, ignore=shutil.ignore_patterns(
        "__pycache__", "*.so", "*.pyd"))
    shutil.copyfile(artifacts["_native"], package / "_native.so")
    shutil.copyfile(PROBES / "door.py", work / "door.py")
    return {"C": [work / "c"], "C++": [work / "cpp"], "Go": [work / "go-door"],
            "Rust": [work / "rust"], "Python": [sys.executable, "-B", work / "door.py"]}
