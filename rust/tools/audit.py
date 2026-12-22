"""Join public behavior, native access and ABI coverage into one TSV report."""
import csv
import re
import sys

from check_abi import ROOT, SYS, probe_sources

RUST = ROOT / "rust"
CRATE = RUST / "opendoors"


def table(name):
    with (RUST / name).open(encoding="utf-8") as stream:
        yield from csv.DictReader(stream, delimiter="\t")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def surface(platform):
    """Include nested bitmap union members, which are absent from the C inventory."""
    raw = (SYS / "src" / f"{platform}.rs").read_text()
    enums = set(re.findall(r"pub const (\w+): tOD\w+ =", raw))
    structs = dict(re.findall(r"pub (?:struct|union) (tOD\w+) \{(.*?)\n\}", raw, re.S))

    def fields(name, prefix):
        for prop, ty in re.findall(r"pub (\w+): ([^,\n]+)", structs[name]):
            label = prefix + "." + ("type" if prop == "type_" else prop)
            yield label
            if "__bindgen" in ty:
                yield from fields(ty, label)

    members = {field for name in structs if name != "tODControl" and "__bindgen" not in name
               for field in fields(name, name)}
    c, _ = probe_sources(platform)
    for member in members:
        owner, field = member.split(".", 1)
        require(f"offsetof({owner}, {field})" in c, f"absent ABI probe for {member}")
    return {("enum-value", n) for n in enums} | {("struct-field", n) for n in members}


def scope(kind, name, platforms):
    if kind.startswith("personality-"):
        return "Windows console static or bundled, absent from DLL"
    if name.startswith("od_local_bitmap_"):
        return "local graphical display required"
    if name in {"od_help_callback", "od_config_callback", "od_app_icon", "od_cmd_show"}:
        return "Windows GUI frame"
    if (name.startswith("pdef_") or name in {"od_mps", "ODMPSEnable", "od_default_personality",
            "od_add_personality", "od_set_personality", "od_set_statusline"}):
        return "Windows console personalities"
    if name == "od_parse_cmd_line":
        return "Unix argv or Windows GUI command tail"
    if name == "od_parse_cmd_line_cons":
        return "Windows console argv"
    if name in {"od_reg_key", "od_reg_name", "od_max_key_latency", "od_nocopyright",
                "od_swapping_path", "od_swapping_noems", "od_swapping_disable"}:
        return "compatibility storage on Unix and Windows"
    return " and ".join(p for p in ("unix", "windows") if p in platforms) or "DOS only"


def inventory():
    contract = {(row["kind"], row["name"]): row for row in table("contract.tsv")}
    extra = surface("unix")
    require(extra == surface("windows"), "review platform-specific fields or enum values")
    expected = set(contract) | {(k, n) for k, n in extra if ("constant", n) not in contract}
    result = {}
    entries = {}

    def record(kind, name, status, methods, test, access, behavior, applicability):
        key = kind, name
        require(key in expected and key not in result, f"unexpected or duplicate {key}")
        require(behavior and applicability, f"incomplete description for {key}")
        result[key] = dict(status=status, methods=methods, test=test, access=access,
                           scope=applicability, behavior=behavior)

    access = {}
    for row in table("access.tsv"):
        modes = set(row["access"].split())
        require(modes and modes <= set("startup managed callback read write clear cancel physical".split()), row)
        for n in row["fields"].split():
            require(n not in access, f"duplicate field {n}")
            access[n] = row
        if row["additional_methods"] != "-":
            test = (CRATE / "tests" / row["test"]).read_text()
            for method in row["additional_methods"].split():
                owner, fn = method.split("::")
                page = ROOT / f"docs/reference/rust/{owner}-{fn}.md"
                require(method in page.read_text() and f".{fn}(" in test, f"missing coverage of {method}")
    require(set(access) == {n for k, n in contract if k == "control-field"}, "field access inventory mismatch")

    kinds = {n: k for k, n in contract if k not in {"constant", "type", "compatibility-alias"}}
    for row in table("capabilities.tsv"):
        for n in row["native"].split():
            kind = kinds[n]
            status = row["status"]
            require(status == ("internal" if n == "user_credit" else "mapped"), f"unresolved {n}")
            methods, test = row["methods"], row["test"]
            field = access.get(n)
            if field and field["additional_methods"] != "-":
                methods += " " + field["additional_methods"]
                test += " " + field["test"]
            record(kind, n, status, methods, test, field["access"] if field else "operation",
                   row["behavior"], scope(kind, n, contract[kind, n]["platforms"]))
            entries[n] = result[kind, n]

    def via(kind, name, targets, note, status):
        refs = [entries[key] for key in targets]
        require(all(r["status"] == "mapped" for r in refs), f"unmapped equivalent of {name}")
        def join(column):
            return " ".join(dict.fromkeys(word for item in refs for word in item[column].split()))
        record(kind, name, status, join("methods"), join("test"), join("access"), note,
               ", ".join(dict.fromkeys(r["scope"] for r in refs)))

    version = "opendoors::HEADER_VERSION"
    require("pub const HEADER_VERSION:" in (CRATE / "src/lib.rs").read_text()
            and version in (CRATE / "tests/metadata.rs").read_text(), "missing version constant")
    entries[version] = dict(status="mapped", methods=version, test="metadata.rs",
                            access="constant", scope="unix and windows")
    for row in table("values.tsv"):
        kind = row["kind"]
        for n in row["native"].split():
            if row["via"] == "-":
                require(kind == "constant" and (contract[kind, n]["layer"] == "native" or
                        n in {"MAYBE", "CURRENT", "IRET"}), f"missing equivalent for {n}")
                record(kind, n, "native", "-", "check_abi.py", "representation", row["representation"],
                       scope(kind, n, contract[kind, n]["platforms"]))
            else:
                via(kind, n, row["via"].split(), row["representation"], "mapped")
            if kind == "constant":
                entries[n] = result[kind, n]

    header = (ROOT / "include/OpenDoor.h").read_text()
    aliases = dict(re.findall(r"^#define[ \t]+(\w+)[ \t]+(?:od_control\.)?(\w+(?:\[\d+\])?)", header, re.M))
    for kind, name in contract:
        if kind != "compatibility-alias":
            continue
        if name == "od_init_with_config":
            via(kind, name, ["od_config_file", "od_config_function", "od_init"],
                "Obsolete combined startup macro", "alias")
            continue
        chain = [name]
        while ("compatibility-alias", chain[-1]) in contract:
            target = aliases[chain[-1]]
            require(target not in chain, f"alias cycle at {target}")
            chain.append(target)
        via(kind, name, [chain[-1].split("[")[0]], " -> ".join(chain), "alias")
    require(expected == set(result), f"unreviewed items: {expected - set(result)}")
    return result


if __name__ == "__main__":
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    writer.writerow(["kind", "name", "status", "methods", "test", "access", "scope", "behavior"])
    for key, record in sorted(inventory().items()):
        writer.writerow([*key, *record.values()])
