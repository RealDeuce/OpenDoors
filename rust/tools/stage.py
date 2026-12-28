"""Prepare a new standalone workspace for cargo package or cargo publish."""
import argparse
from pathlib import Path
import re
import shutil

RUST = Path(__file__).resolve().parents[1]
ROOT = RUST.parent


def native_files():
    # Include resources opened by relative name by rc.exe and windres on Windows.
    build = (ROOT / "src/CMakeLists.txt").read_text()
    for pattern in (r"set\(OPENDOORS_SOURCES([^)]+)\)",
                    r"if\(WIN32\)\s+list\(APPEND OPENDOORS_SOURCES([^)]+)"):
        for name in re.search(pattern, build)[1].split():
            yield ROOT / "src" / name
    yield ROOT / "VERSION"
    profile = ROOT / "tools/local-display/bundled"
    yield from sorted(profile.glob("*.txt"))
    yield from sorted(profile.glob("*.h"))
    for line in (profile / "sources.txt").read_text().splitlines():
        yield ROOT / line.split()[1]
    console = ROOT / "third_party/st_console"
    yield from sorted(console.rglob("*.h"))
    yield console / "LICENSE"
    yield console / "src/text/unicode_text/LICENSE.UNICODE"
    for pattern in ("include/*.h", "src/*.h", "src/*.ico", "src/*.bmp",
                    "third_party/trio/*.c", "third_party/trio/*.h", "third_party/trio/README"):
        yield from sorted(ROOT.glob(pattern))


def stage(dest):
    dest.mkdir(parents=True, exist_ok=False)
    for name in ("Cargo.toml", "Cargo.lock"):
        shutil.copyfile(RUST / name, dest / name)
    for crate in ("opendoors", "opendoors-sys"):
        for pattern in ("Cargo.toml", "LICENSE", "README.md", "*.rs", "src/**/*.rs",
                        "tests/**/*.rs", "examples/**/*.rs"):
            for source in sorted((RUST / crate).glob(pattern)):
                path = dest / source.relative_to(RUST)
                path.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, path)
    for source in native_files():
        path = dest / "opendoors-sys/native" / source.relative_to(ROOT)
        path.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, path)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, help="new directory, outside rust/")
    dest = parser.parse_args().destination.resolve()
    if dest == RUST or RUST in dest.parents:
        parser.error("choose a location outside rust/")
    if dest.exists():
        parser.error(f"{dest} already exists")
    stage(dest)
