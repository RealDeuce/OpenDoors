#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.0-or-later
"""Compare C++ coverage and direct V6 dependencies with the native inventory."""
import csv
import json
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[2]


def check():
    contract = json.loads((ROOT / "tests/acceptance/public-contract.json").read_text())
    native = {(row["kind"], row["name"]): row for row in contract["coverage"]}
    cpp = ROOT / "cpp"
    tests = {p.stem for p in (cpp / "tests").glob("*.cpp")}
    cmake = (cpp / "CMakeLists.txt").read_text()
    mapped = set()
    dependencies = {"function": set(), "control-field": set()}
    with (cpp / "contract.tsv").open(encoding="utf-8") as file:
        for group in csv.DictReader(file, delimiter="\t"):
            kind, owner = group["kind"], group["owner"]
            if not group["disposition"] or not group["names"].split():
                raise SystemExit(f"empty contract group {group}")
            if owner != "native" and (owner not in tests or f"tests/{owner}.cpp" not in cmake):
                raise SystemExit(f"unknown test owner {owner}")
            for name in group["names"].split():
                key = kind, name
                if key in mapped or key not in native:
                    raise SystemExit(f"duplicate or unknown {key}")
                mapped.add(key)
                row = native[key]
                if owner == "native":
                    if not row["evidence"] or not set(row["evidence"]) <= contract["tests"].keys():
                        raise SystemExit(f"missing native test evidence for {key}")
                elif not {"unix", "windows"} <= set(row["platforms"]):
                    raise SystemExit(f"review platform-specific use of {key}")
                elif kind in dependencies:
                    dependencies[kind].add(name)
    if mapped != native.keys():
        raise SystemExit(f"unreviewed public entries {native.keys() - mapped}")
    source = "\n".join(p.read_text(encoding="utf-8")
                       for p in (ROOT / "include/opendoors").rglob("*.hpp"))
    source = re.sub(r"//[^\n]*|/\*.*?\*/", "", source, flags=re.S)
    names = set(re.findall(r"\b\w+\b", source))
    for kind, covered in dependencies.items():
        used = {name for k, name in native if k == kind and name in names}
        if covered != used:
            raise SystemExit(f"review C++ {kind} mapping {covered ^ used}")
    print(f"C++ scope covers {len(mapped)} entries, including "
          f"{len(dependencies['function'])} native calls and "
          f"{len(dependencies['control-field'])} control fields")


if __name__ == "__main__":
    check()
