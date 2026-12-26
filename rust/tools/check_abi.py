"""Compare an installed OpenDoors SDK with a standalone Cargo consumer."""

import difflib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SYS = ROOT / "rust/opendoors-sys"
CONTRACT = ROOT / "tests/acceptance/public-contract.json"
# These are preprocessor directives, platform selectors and C pointer casts.
C_MACROS = set("""
ODAPIDEF ODCALL ODCALLBACK ODFAR ODPLAT_NIX ODPLAT_WIN32 ODVCALL OD_API_VAR_DECL
OD_API_VAR_DEFN OD_DLL OD_EXPORT OD_GLOBAL_CONV OD_IMPORT OD_NAMING_CONVENTION
OD_WIN32_STATIC INCLUDE_CONFIG_FILE INCLUDE_LOGFILE INCLUDE_MPS NO_CONFIG_FILE
NO_LOGFILE NO_MPS PER_OD_ONEROW PER_OPENDOORS PER_PCBOARD PER_RA PER_WILDCAT
""".split())


def c_type(rust):
    """Translate the subset of bindgen types used in function declarations."""
    rust = rust.removeprefix("::std::os::raw::")
    if rust.startswith("*mut "):
        return c_type(rust[5:]) + " *"
    if rust.startswith("*const "):
        return c_type(rust[7:]) + " const *"
    return {"usize": "size_t", "c_int": "int", "c_char": "char", "c_uchar": "unsigned char",
            "c_void": "void", "OD_PERSONALITY_PROC": "OD_PERSONALITY_PROC *"}.get(rust, rust)


def signatures(source):
    declarations = re.findall(
        r'unsafe extern "(\w+)" \{\s+pub fn (\w+)\((.*?)\)(?: -> ([^;]+))?;',
        source, re.DOTALL)
    for abi, name, args, result in declarations:
        params = [c_type(arg.strip().split(": ")[-1])
                  for arg in args.split(",") if arg.strip()]
        convention = {"C": "", "system": "WINAPI"}[abi]
        pointer = f"{c_type(result or 'void')} ({convention} *)({', '.join(params) or 'void'})"
        yield name, f'_Static_assert(_Generic(&{name}, {pointer}: 1, default: 0), "{name}");'


def probe_sources(platform, *, static=False):
    source = (SYS / "src" / f"{platform}.rs").read_text()
    contract = json.loads(CONTRACT.read_text())["coverage"]

    def names(kind):
        return {i["name"] for i in contract if i["kind"] == kind and platform in i["platforms"]}

    c = ['#include <stddef.h>', '#include <stdio.h>', '#include "OpenDoor.h"']
    expected = names("function")
    console = platform == "windows" and static
    if console:
        # Select the companion API after OpenDoor.h so the console parser
        # alias cannot mask the ordinary Windows od_parse_cmd_line symbol.
        c.extend(["#define OD_WINDOWS_CONSOLE", '#include "ODStat.h"'])
        source += (SYS / "src/windows_console.rs").read_text()
        expected |= names("personality-function")
    # Both historical spellings still name the NetMail field.
    c.extend(['_Static_assert(offsetof(tODControl, user_credit) == '
              'offsetof(tODControl, user_net_credit), "user_credit alias");',
              '_Static_assert(offsetof(tODControl, caller_credit) == '
              'offsetof(tODControl, user_net_credit), "caller_credit alias");'])
    rust = ["use opendoors_sys::*;", "use std::mem::{align_of,offset_of,size_of};",
            "fn main() {"]
    functions = dict(signatures(source))
    if functions.keys() != expected:
        sys.exit(f"{platform} function mismatch: {functions.keys() ^ expected}")
    c.extend(functions.values())
    for name in functions:
        rust.append(f"std::hint::black_box({name} as *const ());")

    c.append("int main(void) {")

    def compare(label, c_expr, rust_expr):
        c.append(f'printf("{label} %lld\\n", (long long)({c_expr}));')
        rust.append(f'println!("{label} {{}}", ({rust_expr}) as i64);')

    if console:
        compare("sizeof.szStatusText", "sizeof(szStatusText)",
                "std::mem::size_of::<[std::ffi::c_char; 80]>()")
        rust.append("let status: *mut [std::ffi::c_char; 80] = std::ptr::addr_of_mut!(szStatusText);")
        rust.append("std::hint::black_box(status);")

    for name in sorted(names("type")):
        if name in ("tODBitmap", "tODFileLock", "tODTerminal", "tODCanvas"):  # opaque
            continue
        native = name + " *" if name in ("OD_COMPONENT", "OD_PERSONALITY_PROC") else name
        compare(f"sizeof.{name}", f"sizeof({native})", f"size_of::<{name}>()")
        compare(f"align.{name}", f"_Alignof({native})", f"align_of::<{name}>()")
        if re.search(rf"pub type {name} =", source) and native == name:
            compare(f"signed.{name}", f"(({name})-1 < ({name})0)", f"{name}::MIN != 0")

    for struct, body in re.findall(r"pub struct (tOD\w+) \{(.*?)\n\}", source, re.DOTALL):
        if "__bindgen" in struct:
            continue
        fields = re.findall(r"pub (\w+):", body)
        # The C inventory omits the function-pointer array. Probe its layout too.
        expected = names("control-field") | {"od_hot_function"}
        if struct == "tODControl" and set(fields) != expected:
            sys.exit(f"{platform} control field mismatch: {set(fields) ^ expected}")
        if struct == "tODBitmapEvent":
            fields += ["data.key", "data.mouse", "data.mouse.x", "data.mouse.y", "data.mouse.wheel_x",
                       "data.mouse.wheel_y", "data.mouse.buttons"]
        for field in fields:
            cname = "type" if field == "type_" else field
            compare(f"{struct}.{field}", f"offsetof({struct}, {cname})",
                    f"offset_of!({struct}, {field})")

    constants = names("constant") - C_MACROS
    # Include extra enum values and numeric aliases emitted by bindgen.
    constants.update(re.findall(r"pub const (\w+):", source))
    for name in sorted(constants):
        if name == "DIRSEP_STR":
            for index in range(2):
                compare(f"{name}.{index}", f"{name}[{index}]", f"{name}[{index}]")
        else:
            compare(name, name, name)
    c.append("return 0; }")
    rust.append("}")
    return "\n".join(c), "\n".join(rust)


def static_link():
    """Match the default-feature consumer's build.rs library selection."""
    default = "shared" if "OPENDOORS_PREFIX" in os.environ else "static"
    return os.environ.get("OPENDOORS_LINK", default) == "static"


def check(work, prefix):
    os.environ["OPENDOORS_LOCAL_DISPLAY"] = "off"
    windows = os.name == "nt"
    static = static_link()
    c, rust = probe_sources("windows" if windows else "unix", static=static)
    (work / "abi.c").write_text(c)
    (work / "src").mkdir()
    (work / "src/main.rs").write_text(rust)
    (work / "tests").mkdir()
    shutil.copyfile(SYS / "tests/local.rs", work / "tests/local.rs")
    safe = ROOT / "rust/opendoors"
    shutil.copyfile(safe / "tests/portable.rs", work / "tests/portable.rs")
    (work / "Cargo.toml").write_text(
        '[workspace]\n[package]\nname = "abi-consumer"\nversion = "0.0.0"\nedition = "2021"\n'
        '[dependencies]\nopendoors-sys = { path = ' + json.dumps(str(SYS)) + ' }\n'
        '[dev-dependencies]\nopendoors = { path = ' + json.dumps(str(safe)) + ' }\n')
    dest = work / ("abi.exe" if windows else "abi")
    compiler = os.environ.get("CC", "cl" if windows else "cc")
    flags = [f"-I{prefix / 'include'}"]
    if windows and static:
        flags.append("-DOD_WIN32_STATIC")
    if Path(compiler).stem == "cl":
        args = ["/nologo", "/std:c11", "abi.c", "/Fe:abi.exe"]
    else:
        args = ["-std=c11", "abi.c", "-o", str(dest)]
    subprocess.run([compiler, *flags, *args], cwd=work, check=True, timeout=60)
    native = subprocess.check_output([str(dest)], cwd=work, text=True, timeout=15)
    actual = subprocess.check_output(["cargo", "run", "--offline", "--quiet"],
                                     cwd=work, text=True, timeout=120)
    if native != actual:
        sys.stderr.writelines(difflib.unified_diff(
            native.splitlines(True), actual.splitlines(True), "C", "Rust"))
        sys.exit("ABI mismatch")
    print(f"{len(native.splitlines())} layout and constant checks matched", flush=True)
    subprocess.run(["cargo", "test", "--tests", "--offline", "--locked"],
                   cwd=work, check=True, timeout=120)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="opendoors-abi-") as directory:
        check(Path(directory), Path(os.environ.get("OPENDOORS_PREFIX", ROOT)))
