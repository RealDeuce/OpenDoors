"""Rehearse the Python distribution with local tools and cached crates."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import venv
import zipfile

from stage import LICENSE_FILES, PACKAGE, ROOT, stage

WHEEL_FEATURES = ("local-display",)


def run(*args, cwd=ROOT, env=None, timeout=600):
    print("+", *args, flush=True)
    subprocess.run(args, cwd=cwd, env=env, check=True, timeout=timeout)


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def unpack(archive, source, dest):
    with tarfile.open(archive) as tar:
        tar.extractall(dest, filter="data")
    tree, = dest.iterdir()
    for file in source.rglob("*"):
        if file.is_file() and file.name != "pyproject.toml":
            copy = tree / file.relative_to(source)
            require(copy.is_file(), f"missing source file {copy}")
            if file.suffix != ".toml":
                require(copy.read_bytes() == file.read_bytes(), f"source changed {copy}")
    return tree


def check_wheel(wheel, work):
    require("-cp311-abi3-" in wheel.name, f"unexpected wheel tag {wheel}")
    with zipfile.ZipFile(wheel) as wheel_zip:
        names = wheel_zip.namelist()
        for file in ("opendoors/py.typed", "opendoors/_native.pyi", "opendoors/testing.py", "opendoors/__init__.py"):
            require(any(n.endswith(file) for n in names), f"missing {file}")
        for name, source in LICENSE_FILES.items():
            matches = [n for n in names if n.endswith(f".dist-info/licenses/{name}")]
            require(len(matches) == 1, f"expected one wheel license file for {name}")
            require(wheel_zip.read(matches[0]) == source.read_bytes(), f"changed notice {name}")
        extension, = [n for n in names if n.endswith((".pyd", ".so"))]
        module = wheel_zip.extract(extension, work)
    inspector = (["dumpbin", "/dependents"] if os.name == "nt" else
                 ["otool", "-L"] if sys.platform == "darwin" else ["ldd"])
    dependencies = subprocess.check_output([*inspector, module], text=True)
    print(dependencies)
    require("odoors" not in dependencies.lower() and "not found" not in dependencies.lower(),
            "wheel requires external SDK or missing runtime")


def consumer(wheel, work):
    work.mkdir()
    check_wheel(wheel, work/"inspect")
    venv.EnvBuilder(with_pip=False).create(work/"env")
    interpreter = work/"env"/("Scripts/python.exe" if os.name == "nt" else "bin/python")
    clean = dict(os.environ, PATH=str(interpreter.parent))
    for key in ("PYTHONPATH", "LD_LIBRARY_PATH", "DYLD_LIBRARY_PATH", "PYTHONHOME"):
        clean.pop(key, None)
    run(sys.executable, "-m", "pip", "--python", interpreter, "install", "--no-index",
        "--no-deps", "--only-binary=:all:", wheel, cwd=work, env=clean)
    script = work/"consumer.py"
    script.write_text("""from pathlib import Path
import sys
import opendoors

assert Path(opendoors.__file__).resolve().is_relative_to(Path(sys.prefix).resolve())
with opendoors.Door(local=True, silent=True) as door:
    door.println(f"Hello, {door.user.name}!")
    door.poll()
""")
    run(interpreter, "-I", script, cwd=work, env=dict(clean, OPENDOORS_LOCAL_DISPLAY="off"))
    run("mypy", "--strict", "--python-executable", interpreter, script,
        PACKAGE/"tests/typing_consumer.py", cwd=work)
    run(interpreter, "-I", "-B", "-m", "unittest", "discover", "-s", PACKAGE/"tests",
        "-v", cwd=work, env=clean)


def verify(work, dist):
    env = os.environ
    env.update(PYTHONDONTWRITEBYTECODE="1", CARGO_NET_OFFLINE="true", PIP_NO_INDEX="1",
               MYPY_CACHE_DIR=str(work/"mypy"))
    for key in ("OPENDOORS_PREFIX", "OPENDOORS_LINK", "CARGO_TARGET_DIR"):
        env.pop(key, None)
    run(sys.executable, PACKAGE/"tools/test_package.py")
    run(sys.executable, ROOT/"rust/tools/test_contract.py")
    run("cargo", "fmt", "--check", cwd=PACKAGE)
    run("cargo", "clippy", "--locked", "--offline", "--", "-D", "warnings", cwd=PACKAGE)
    run("mypy", "--strict", "py", "examples", cwd=PACKAGE)
    run("cargo", "test", "--locked", "--offline", "-p", "opendoors", "--features", "binding,async",
        "--test", "binding", "--test", "screen", "--test", "transport", cwd=ROOT/"rust")
    run("cargo", "build", "--locked", "--offline", "-p", "opendoors", "--example",
        "vote", cwd=ROOT/"rust")
    env["PYTHON_DOOR_RUST_VOTE"] = str(ROOT/"rust/target/debug/examples"/
                                        ("vote.exe" if os.name == "nt" else "vote"))
    # The Windows C examples use the GUI subsystem.
    if os.name != "nt":
        run("cmake", "-S", ROOT, "-B", work/"c", "-DBUILD_TESTING=OFF",
            "-DOPENDOORS_BUILD_SHARED=OFF")
        run("cmake", "--build", work/"c", "--target", "ex_hello", "ex_ski", "ex_vote",
            "--parallel", "4")
        env["PYTHON_DOOR_C_VOTE"] = str(work/"c/bin/ex_vote")

    source = work/"source"
    stage(source)
    candidate = work/"candidate"
    build_env = dict(env, CARGO_TARGET_DIR=str(work/"primary-target"))
    run("maturin", "sdist", "-o", candidate, cwd=source, env=build_env)
    archive, = candidate.glob("*.tar.gz")
    tree = unpack(archive, source, work/"unpacked")
    flags = ["--release", "--locked", "--offline", "-i", sys.executable,
             "--features", ",".join(WHEEL_FEATURES)]
    run("maturin", "build", *flags, "-o", candidate, cwd=source, env=build_env)
    wheel, = candidate.glob("*.whl")
    consumer(wheel, work/"primary")
    run("maturin", "build", *flags, "-o", work/"rebuilt", cwd=tree)
    rebuilt, = (work/"rebuilt").glob("*.whl")
    require(rebuilt.name == wheel.name, "rebuilt wheel tags changed")
    consumer(rebuilt, work/"secondary")
    run(sys.executable, ROOT/"unit/tools/inventory.py", "--check")
    run(sys.executable, ROOT/"unit/tools/check.py")
    for tool in ("check_api_docs.py", "check_public_contract.py", "check_version.py"):
        run(sys.executable, ROOT/"tools"/tool)
    for config in ("mkdocs.yml", "mkdocs-release.yml"):
        run("mkdocs", "build", "--strict", "-f", config, "--site-dir", work/(config+".site"))
    dist.mkdir(parents=True, exist_ok=True)
    for file in (wheel, archive):
        print(hashlib.sha256(file.read_bytes()).hexdigest(), file.name)
        shutil.copyfile(file, dist/file.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--offline", action="store_true", help="offline is always enabled")
    parser.add_argument("--dist", type=Path, default=ROOT/"build/python-dist")
    options = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="opendoors-python-") as directory:
        verify(Path(directory).resolve(), options.dist.resolve())
