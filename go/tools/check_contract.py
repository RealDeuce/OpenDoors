"""Require one explicit Go disposition and test owner for every C contract entry."""

import csv
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]


def rows(name):
    with (ROOT / name).open(encoding="utf-8") as file:
        yield from csv.DictReader(file, delimiter="\t")


def check():
    contract = json.loads((ROOT / "tests/acceptance/public-contract.json").read_text())
    native = {(row["kind"], row["name"]): row for row in contract["coverage"]}
    # Rust also inventories this callback array by its ABI offset. It has
    # no separate public-contract row. Require the native ABI test for it.
    native.setdefault(("control-field", "od_hot_function"),
                      {"platforms": ["windows", "unix", "dos16", "dos32"],
                       "evidence": ["surface.abi"]})
    rust = {(row["kind"], row["name"]): row for row in rows("rust/contract.tsv")}
    tests = set()
    for path in (ROOT / "go/opendoors").glob("*_test.go"):
        tests.update(re.findall(r"^func (Test\w+)\(", path.read_text(encoding="utf-8"), re.M))
    seen = set()
    calls = {"function": set(), "control-field": set()}
    for group in rows("go/contract.tsv"):
        for name in group["names"].split():
            key = group["kind"], name
            if key in seen or key not in native or key not in rust:
                raise SystemExit(f"duplicate or unknown entry {key}")
            seen.add(key)
            row = native[key]
            if (rust[key]["platforms"].split(",") != row["platforms"]
                    or rust[key]["layer"] != group["rust"]):
                raise SystemExit(f"review changed Rust or native contract for {key}")
            test = group["owner"]
            if test == "native":
                if not row["evidence"] or not set(row["evidence"]) <= contract["tests"].keys():
                    raise SystemExit(f"missing native evidence for {key}")
            elif test not in tests:
                raise SystemExit(f"unknown Go test {test} for {key}")
            if group["kind"] in calls and group["layer"] == "bridge":
                calls[group["kind"]].add(name)
            if not group["disposition"]:
                raise SystemExit(f"missing disposition for {key}")
    if seen != native.keys() or seen != rust.keys():
        raise SystemExit(f"review {(native.keys() | rust.keys()) - seen}")
    backend = ROOT / "go/opendoors/internal/native"
    source = (backend / "bridge.c").read_text()
    source += "\n".join(path.read_text() for path in backend.glob("*.go"))
    for kind, pattern in (("function", r"\b(od_\w+)\("), ("control-field", r"control->(\w+)")):
        actual = set(re.findall(pattern, source))
        if calls[kind] != actual:
            raise SystemExit(f"review {kind} use in the V6 bridge: {calls[kind] ^ actual}")
    print(f"Go scope covers {len(contract['coverage'])} public entries and {len(seen)} Rust rows")


if __name__ == "__main__":
    check()
