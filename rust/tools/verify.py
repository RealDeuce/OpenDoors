"""Build a private SDK and run the offline Rust verification suite."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

RUST = Path(__file__).resolve().parents[1]
ROOT = RUST.parent


def verify(work, options):
    sdk = work / "sdk"
    native = work / "native"
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1", CARGO_NET_OFFLINE="true",
               OPENDOORS_PREFIX=str(sdk), RUSTDOCFLAGS="-D warnings",
               TMPDIR=str(work), TMP=str(work), TEMP=str(work))
    env.pop("BBSDEV_DRP", None)
    env["CARGO_TARGET_DIR"] = str(work / "cargo")
    env["OPENDOORS_LOCAL_DISPLAY"] = "off"

    def run(*args):
        print("+", *args, flush=True)
        subprocess.run(args, cwd=RUST, env=env, check=True, timeout=600)

    run("rustc", "-vV")
    run("cargo", "--version")
    run("cmake", "--version")
    print("SDK", sdk, "target", env.get("CARGO_BUILD_TARGET", "host"), flush=True)
    config = ["cmake", "-S", ROOT, "-B", native,
              "-DBUILD_TESTING=OFF", "-DCMAKE_BUILD_TYPE=Release",
              "-DCMAKE_INSTALL_LIBDIR=lib", f"-DCMAKE_INSTALL_PREFIX={sdk}"]
    if options.generator:
        config += ["-G", options.generator]
    if options.architecture:
        config += ["-A", options.architecture]
    if options.local_display:
        config += ["-DOPENDOORS_BUILD_LOCAL_DISPLAY=ON", "-DSYNCTERM_DEPENDENCY_DOWNLOADS=OFF"]
    run(*config)
    # On macOS concurrent example targets can race copying door.cfg and
    # DORINFO1.DEF to the same output directory after linking.
    jobs = "1" if sys.platform == "darwin" else "4"
    run("cmake", "--build", native, "--config", "Release", "--parallel", jobs)
    run("cmake", "--install", native, "--config", "Release")
    # Multi-config generators put binaries under bin/Release.
    binaries = native / "bin"
    if (binaries / "Release").is_dir():
        binaries /= "Release"
    suffix = ".exe" if os.name == "nt" else ""
    for name in ("chat", "diag", "hello", "music", "ski", "vote"):
        if not (binaries / ("ex_" + name + suffix)).is_file():
            sys.exit(f"C example missing from {binaries}: ex_{name}")
    for data in ("door.cfg", "DORINFO1.DEF"):
        if (binaries / data).read_bytes() != (ROOT / "examples/data" / data).read_bytes():
            sys.exit(f"example data mismatch: {data}")
    run(sys.executable, "tools/test_stage.py")
    run(sys.executable, "tools/test_bundled.py")
    run(sys.executable, "tools/test_consumer.py")
    # Native tests use the freshly installed shared library on all hosts.
    loader = {"win32": "PATH", "darwin": "DYLD_LIBRARY_PATH"}.get(sys.platform, "LD_LIBRARY_PATH")
    directory = sdk / ("bin" if os.name == "nt" else "lib")
    env[loader] = os.pathsep.join(filter(None, [str(directory), env.get(loader)]))
    if options.bindings:
        run(sys.executable, "tools/bindings.py", "--check", "--platform", options.bindings)
    run(sys.executable, "tools/test_contract.py")
    run(sys.executable, "tools/test_sdk.py")
    run(sys.executable, "tools/test_package.py")
    run(sys.executable, ROOT / "tools/check_public_contract.py")
    run("cargo", "fmt", "--all", "--", "--check")
    common = ["--workspace", "--offline", "--locked"]
    target = Path(env["CARGO_TARGET_DIR"]) / env.get("CARGO_BUILD_TARGET", "")
    for mode in ("shared", "static", "bundled"):
        if mode == "bundled":
            env.pop("OPENDOORS_PREFIX")
            env.pop("OPENDOORS_LINK", None)
        else:
            env["OPENDOORS_LINK"] = mode
            run("cargo", "test", *common, "--no-default-features", "-p", "opendoors",
                "--test", "portable")
        print(f"Checking {mode} linkage", flush=True)
        run(sys.executable, "tools/check_abi.py")
        run("cargo", "clippy", *common, "--all-targets", "--", "-D", "warnings")
        run("cargo", "test", *common, "--all-targets")
        run("cargo", "test", *common, "--doc")
        run("cargo", "build", *common, "--examples")
        examples = target / "debug/examples"
        run(sys.executable, "tools/test_examples.py", "--bin", examples,
            "--c-vote", binaries / ("ex_vote" + suffix),
            *(["--extended"] if options.extended else []))
    run("cargo", "test", *common, "--features", "opendoors/async", "--test", "async_door")
    run("cargo", "clippy", *common, "--features", "opendoors/async", "--all-targets", "--", "-D", "warnings")
    run("cargo", "doc", *common, "--features", "opendoors/async", "--no-deps")
    run(sys.executable, "tools/manual.py", "--check-rustdoc", target / "doc/opendoors")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator", help="CMake generator")
    parser.add_argument("--architecture", help="CMake generator platform, e.g. Win32")
    parser.add_argument("--local-display", action="store_true")
    parser.add_argument("--extended", action="store_true",
                        help="include longer multi-process transport checks")
    parser.add_argument("--bindings", choices=["unix", "windows", "all"],
                        help="also check regeneration on a maintainer host")
    options = parser.parse_args()
    (ROOT / "build").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="rust-verify-", dir=ROOT / "build") as work:
        verify(Path(work), options)


if __name__ == "__main__":
    main()
