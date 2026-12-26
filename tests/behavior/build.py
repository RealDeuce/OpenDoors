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


def build(work):
    env = dict(os.environ, CARGO_NET_OFFLINE="true", GOTOOLCHAIN="local", GOPROXY="off",
               GOWORK="off", GOCACHE=str(work / "go-cache"), PYO3_PYTHON=sys.executable,
               CARGO_TARGET_DIR=str(work / "cargo"))

    def run(*args, **kwargs):
        return subprocess.run(args, check=True, cwd=ROOT, env=env, **kwargs)

    sdk = work / "sdk"
    run("cmake", "-S", ".", "-B", sdk, "-DBUILD_TESTING=OFF",
        "-DOPENDOORS_BUILD_EXAMPLES=OFF", "-DOPENDOORS_BUILD_SHARED=OFF",
        "-DOPENDOORS_BUILD_LOCAL_DISPLAY=OFF")
    run("cmake", "--build", sdk, "--parallel", "4")
    library, = sdk.rglob("libODoors.a")
    for lang, compiler, standard in [("c", "cc", "c99"), ("cpp", "c++", "c++20")]:
        run(compiler, "-std=" + standard, "-Iinclude", PROBES / ("door." + lang),
            library, "-pthread", "-o", work / lang)

    run("go", "build", "-o", work / "go-door", PROBES / "door.go")
    # Ask Cargo for actual artifact paths, including the Rust library used by Python.
    result = run("cargo", "build", "--offline", "--locked", "--manifest-path",
                 "python/Cargo.toml", "--message-format=json-render-diagnostics",
                 stdout=subprocess.PIPE)
    artifacts = {item["target"]["name"]: Path(item["filenames"][0])
                 for item in map(json.loads, result.stdout.splitlines())
                 if item["reason"] == "compiler-artifact"}
    rust = artifacts["opendoors"]
    run("rustc", "--edition=2021", "--extern", f"opendoors={rust}",
        "-L", f"dependency={artifacts['opendoors_sys'].parent}", PROBES / "door.rs", "-o", work / "rust")
    package = work / "opendoors"
    shutil.copytree(ROOT / "python/py/opendoors", package, ignore=shutil.ignore_patterns(
        "__pycache__", "*.so", "*.pyd"))
    shutil.copyfile(artifacts["_native"], package / "_native.so")
    shutil.copyfile(PROBES / "door.py", work / "door.py")
    return {"C": [work / "c"], "C++": [work / "cpp"], "Go": [work / "go-door"],
            "Rust": [work / "rust"], "Python": [sys.executable, "-B", work / "door.py"]}
