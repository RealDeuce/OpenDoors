"""Prepare or check the resource-only Windows objects used by go build."""

import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def generate(check):
    package = ROOT / "go/opendoors/internal/resources"
    with tempfile.TemporaryDirectory() as tmp:
        for arch, target in (("amd64", "x86_64"), ("386", "i686")):
            destination = package / f"odres_windows_{arch}.syso"
            obj = Path(tmp) / destination.name
            subprocess.run([target + "-w64-mingw32-windres", "-i", "ODRes.rc",
                            "-O", "coff", "-o", obj], cwd=ROOT / "src", check=True)
            if check:
                if obj.read_bytes() != destination.read_bytes():
                    raise SystemExit(f"{destination} is stale, run go/tools/resources.py")
            else:
                destination.write_bytes(obj.read_bytes())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    generate(parser.parse_args().check)
