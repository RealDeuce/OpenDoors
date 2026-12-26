"""Publish the safe crate's documented types and link them from method synopses."""
import argparse
import os
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
MANUAL = ROOT / "docs/reference/rust"
SOURCE = ROOT / "rust/opendoors/src"


def description(lines, index):
    """Read the preceding rustdoc, allowing attributes between it and the item."""
    docs = []
    for line in reversed(lines[:index]):
        line = line.strip()
        if line.startswith("///"):
            docs.append(line[3:].strip())
        elif not line.startswith("#["):
            break
    if not docs:
        raise ValueError(f"Undocumented declaration {lines[index]}")
    return " ".join(reversed(docs)).split("```")[0].strip()


def members(lines, index, kind):
    """Read named fields, variants and the fields of struct-like variants."""
    variant = ""
    for i in range(index + 1, len(lines)):
        line = lines[i]
        if line == "}":
            return
        if kind == "struct" and not line.startswith("    pub "):
            continue
        item = line.strip()
        if item.startswith(("#", "/")) or item in ("", "},"):
            continue
        label = item.removeprefix("pub ").rstrip(",")
        if item.endswith(" {"):
            label = variant = item[:-2]
        elif line.startswith("        "):
            label = f"{variant}.{label}"
        if lines[i - 1].strip() == "#[default]":
            label += " (default)"
        yield label, description(lines, i)


def declarations():
    result = {}
    for file in sorted(SOURCE.glob("*.rs")):
        code = file.read_text(encoding="utf-8")
        lines = code.splitlines()
        for i, line in enumerate(lines):
            match = re.match(r"pub (struct|enum|type|const|fn) (\w+)", line)
            if not match:
                continue
            kind, name = match.groups()
            summary = description(lines, i)
            if "#[non_exhaustive]" in lines[max(0, i - 3):i]:
                summary += (" Include a wildcard arm when matching." if kind == "enum"
                            else " This struct is non-exhaustive.")
            if kind == "type":
                summary += f"\n\n```rust\n{line}\n```"
            if kind == "const":
                summary += f"\n\n`{line.split(' =')[0].removeprefix('pub ')}`"
            if kind == "fn":
                summary += f"\n\n```rust\n{line.removesuffix(' {')}\n```"
            rows = list(members(lines, i, kind)) if kind != "fn" and line.endswith(" {") else []
            result[name] = (summary, rows)

        for impl in re.finditer(r"^impl (\w+) \{(.*?)^\}", code, re.M | re.S):
            owner, body = impl.groups()
            block = body.splitlines()
            for i, line in enumerate(block):
                if match := re.match(r"    pub const (\w+):", line):
                    result[owner][1].append((f"{owner}::{match[1]}", description(block, i)))

        # Configuration vocabularies expand into two enums and associated arrays.
        for name, summary, body in re.findall(
                r'vocabulary!\((\w+),\s*"([^"]+)",(.*?)\);', code, re.S):
            rows = [(variant, f"{meaning} Default spelling is `{word}`.")
                    for variant, word, meaning in re.findall(
                        r'(\w+)\s*=>\s*"(\w+)",\s*"([^"]+)"', body)]
            if len(rows) != body.count("=>"):
                raise ValueError(f"Check the {name} vocabulary")
            rows.append((f"{name}::ALL", f"All {len(rows)} entries in native order."))
            result[name] = (summary, rows)
    return result


def render():
    items = declarations()
    pages = {}
    methods = {}
    for path in sorted(MANUAL.glob("*-*.md")):
        owner, method = path.stem.split("-", 1)
        methods.setdefault(owner, []).append(f"[`{method}`]({path.name})")
        text = path.read_text(encoding="utf-8")
        synopsis = text.split("## Synopsis\n", 1)[1].split("```rust", 1)[1].split("```", 1)[0]
        names = set(re.findall(r"\b\w+\b", synopsis)) & items.keys()
        names -= {"Door", "DoorBuilder", "Result"}
        if owner not in {"Door", "DoorBuilder"}:
            names.add(owner)
        text = re.sub(r"^Related types? · .*\n\n", "", text, flags=re.M)
        if names:
            links = " · ".join(f"[`{n}`](types.md#{n.lower()})" for n in sorted(names))
            label = "Related type" if len(names) == 1 else "Related types"
            text = text.replace("## Description", f"{label} · {links}\n\n## Description", 1)
        pages[path.name] = text

    sections = ["# Rust types, fields and options",
                "<!-- Generated from rust/opendoors/src by rust/tools/manual.py. -->",
                "[Rust guide](../../guides/rust.md) · [Session methods](index.md) · "
                "[Display and input](terminal.md) · [Binary I/O and services](services.md)",
                "These names are exported by `opendoors`. Field types follow the field name. "
                "For a variant such as `Wheel.horizontal`, match the enclosing enum and "
                "destructure the named field. Durations use `std::time::Duration`."]
    for name, (summary, rows) in sorted(items.items()):
        def link(match):
            ref = match[1].removeprefix("crate::").replace("Self::", name + "::")
            target = ref.replace("::", "-") + ".md"
            if target in pages:
                return f"[`{ref}`]({target})"
            return f"[`{ref}`](#{ref.split('::')[0].lower()})"

        def format_doc(doc):
            return re.sub(r"\[([\w:]+)\]", link, doc).replace("|", r"\|")

        sections.extend([f"## {name}", format_doc(summary)])
        if name in methods and name not in {"Door", "DoorBuilder"}:
            sections.append("Methods · " + " · ".join(methods[name]))
        related = set()
        for label, _ in rows:
            related.update(re.findall(r"\b\w+\b", label.partition(" ")[2] if ":" in label
                                      else label.partition("(")[2]))
        related = (related & items.keys()) - {name}
        if related:
            links = " · ".join(f"[`{other}`](#{other.lower()})" for other in sorted(related))
            sections.append("Related types · " + links)
        if rows:
            table = ["| Member | Meaning |", "| --- | --- |"]
            table.extend(f"| `{label}` | {format_doc(doc)} |" for label, doc in rows)
            sections.append("\n".join(table))
    pages["types.md"] = "\n\n".join(sections) + "\n"
    return pages


def check_rustdoc(root, pages):
    """Compare the manual with compiled exports, including macro expansions."""
    manual = {p[:-3].replace("-", "::") for p in pages if "-" in p}
    for name, section in re.findall(r"^## (\w+)\n(.*?)(?=^## |\Z)", pages["types.md"], re.M | re.S):
        manual.add(name)
        for key in re.findall(r"^\| `(?:\w+::)?([\w.]+)", section, re.M):
            manual.add(f"{name}::{key}")

    # The reference spans both platforms. Cargo may target a different
    # platform than the Python process that checks the generated HTML.
    target = os.environ.get("CARGO_BUILD_TARGET")
    windows = "windows" in target.split("-") if target else os.name == "nt"
    if windows:
        manual.difference_update({
            "Door::notify_hangup", "DoorBuilder::host_managed_sighup",
            "DoorBuilder::eof_policy", "DoorBuilder::local_stdio", "DoorBuilder::disconnect_on_eof",
        })

    compiled = set()
    for page in root.glob("*.*.html"):
        kind, name, _ = page.name.split(".", 2)
        compiled.add(name)
        # An alias like Result inherits std's variants. Trait methods belong
        # to the trait, so only consider inherent implementations here.
        if kind not in {"struct", "enum"}:
            continue
        html = page.read_text(encoding="utf-8")
        body = re.split(r'id="(?:trait|synthetic|blanket)-implementations"', html, 1)[0]
        for key in re.findall(r'id="(?:method|associatedconstant|structfield|variant)\.([\w.]+)"', body):
            if not key.endswith(".fields"):
                compiled.add(f"{name}::{key.replace('.field.', '.')}")
    if manual != compiled:
        raise ValueError(f"Missing from Rust manual {sorted(compiled - manual)}. "
                         f"Absent from rustdoc {sorted(manual - compiled)}.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check-rustdoc", type=Path, metavar="DIR",
                        help="Compare the current manual to cargo doc output without writing files")
    directory = parser.parse_args().check_rustdoc
    pages = render()
    if directory:
        if not (directory / "index.html").is_file():
            parser.error(f"Missing rustdoc output in {directory}")
        check_rustdoc(directory, pages)
    for filename, content in pages.items():
        path = MANUAL / filename
        if not path.exists() or path.read_text(encoding="utf-8") != content:
            if directory:
                raise SystemExit(f"Stale {path}. Run python3 rust/tools/manual.py")
            path.write_text(content, encoding="utf-8")
