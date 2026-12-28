"""Assemble a standalone source tree without tracking duplicate native files."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys

PACKAGE = Path(__file__).resolve().parents[1]
ROOT = PACKAGE.parent
LICENSE_FILES = {
    "LICENSE": ROOT/"LICENSE",
    "TRIO-NOTICE": ROOT/"third_party/trio/NOTICE",
    "RUST-NOTICES": PACKAGE/"RUST-NOTICES",
    "SYNCTERM-LICENSE": ROOT/"third_party/st_console/LICENSE",
    "UNICODE-LICENSE": ROOT/"third_party/st_console/src/text/unicode_text/LICENSE.UNICODE",
}


def stage(dest: Path) -> None:
    dest.mkdir(parents=True, exist_ok=False)
    subprocess.run([sys.executable, ROOT/"rust/tools/stage.py", dest/"rust"], check=True)
    for pattern in ("Cargo.lock", "README.md", "src/*.rs", "examples/*.py",
                    "py/opendoors/*.py", "py/opendoors/*.pyi", "py/opendoors/py.typed"):
        for source in sorted(PACKAGE.glob(pattern)):
            target = dest / source.relative_to(PACKAGE)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
    for name, source in LICENSE_FILES.items():
        shutil.copyfile(source, dest/name)
    manifest = (PACKAGE/"Cargo.toml").read_text()
    (dest/"Cargo.toml").write_text(manifest.replace('"../rust/opendoors"', '"rust/opendoors"'))
    config = (PACKAGE/"pyproject.toml").read_text()
    config = config.replace("[project]", "[project]\nlicense-files = " + json.dumps(list(LICENSE_FILES)))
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
