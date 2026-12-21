"""Assemble a standalone source tree without tracking duplicate native files."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys

PACKAGE = Path(__file__).resolve().parents[1]
ROOT = PACKAGE.parent


def stage(dest: Path) -> None:
    dest.mkdir(parents=True, exist_ok=False)
    subprocess.run([sys.executable, ROOT/"rust/tools/stage.py", dest/"rust"], check=True)
    for pattern in ("Cargo.lock", "README.md", "src/*.rs", "examples/*.py",
                    "py/opendoors/*.py", "py/opendoors/*.pyi", "py/opendoors/py.typed"):
        for source in sorted(PACKAGE.glob(pattern)):
            target = dest / source.relative_to(PACKAGE)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
    shutil.copyfile(ROOT/"LICENSE", dest/"LICENSE")
    shutil.copyfile(ROOT/"third_party/trio/README", dest/"TRIO-NOTICE")
    manifest = (PACKAGE/"Cargo.toml").read_text()
    (dest/"Cargo.toml").write_text(manifest.replace('"../rust/opendoors"', '"rust/opendoors"'))
    config = (PACKAGE/"pyproject.toml").read_text()
    config = config.replace("[project]", '[project]\nlicense-files = ["LICENSE", "TRIO-NOTICE"]')
    (dest/"pyproject.toml").write_text(config + """
include = [
    { path = "rust/**/*", format = "sdist" },
    { path = "examples/*.py", format = "sdist" },
    { path = "Cargo.lock", format = "sdist" },
]
""")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    stage(parser.parse_args().directory.resolve())
