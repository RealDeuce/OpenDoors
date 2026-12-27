"""Regenerate the reviewed Unix and Windows bindings with bindgen 0.73.2."""
import argparse
import difflib
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
DEST = ROOT / "rust/opendoors-sys/src"


def generate(arch=None, *, console=False):
    flags = ["-std=c11"]
    if arch:
        triple = f"{arch}-w64-mingw32"
        sysroot = subprocess.check_output(
            [f"{triple}-gcc", "-print-sysroot"], text=True).strip()
        # Clang's default here is cdecl. An explicit __cdecl makes bindgen
        # inline function typedefs and drop OD_COMPONENT and OD_PERSONALITY_PROC.
        flags += [f"--target={arch}-w64-windows-gnu", "-U__cdecl", "-D__cdecl=", "-isystem",
                  str(Path(sysroot).resolve() / triple / "include")]
    if console:
        flags += ["-DOD_WINDOWS_CONSOLE", "-DOD_WIN32_STATIC"]
        header = "ODStat.h"
        # Reuse the types already supplied by the main Windows declarations.
        options = ["--allowlist-file", r".*ODStat\.h", "--no-recursive-allowlist"]
    else:
        header = "OpenDoor.h"
        options = ["--allowlist-file", r".*OpenDoor\.h",
                   "--allowlist-var", "TRUE|FALSE|P_NOWAIT|P_WAIT",
                   "--blocklist-item", "DIRSEP|DIRSEP_STR", "--blocklist-type", "od_check_.*"]
    output = subprocess.check_output([
        "bindgen", str(ROOT / "include" / header), *options,
        "--no-doc-comments", "--no-layout-tests", "--no-prepend-enum-name",
        "--no-derive-debug", "--rust-target", "1.85", "--", *flags,
    ], text=True)
    if arch:
        # A Windows DLL exports od_control as DATA. The linker flag alone
        # cannot tell rustc which extern block needs import indirection.
        control = 'unsafe extern "C" {\n    pub static mut od_control:'
        output = output.replace(control,
            '#[cfg_attr(opendoors_windows_dll, link(name = "ODoorW", kind = "dylib"))]\n'
            + control)
        # Normalize pointer widths and WINAPI. Callbacks and both variadic
        # printf functions retain the C calling convention.
        output = re.sub(r"pub type ULONG_PTR = .*;", "pub type ULONG_PTR = usize;", output)
        if arch == "i686":
            output = output.replace('extern "stdcall"', 'extern "system"')
        else:
            output = re.sub(r'extern "C"(?= \{\n    pub fn (?!(?:od_printf|ODScrnPrintf|ODConfigInit|ODLogEnable|ODMPSEnable|pdef_\w+)\())',
                            'extern "system"', output)
        # MSVC uses signed int for these enums. MinGW selects unsigned int.
        output = re.sub(r"pub type (tOD\w+) = ::std::os::raw::c_uint;",
                        r'#[cfg(target_env = "msvc")]\npub type \1 = i32;\n'
                        r'#[cfg(not(target_env = "msvc"))]\npub type \1 = u32;', output)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--platform", choices=["unix", "windows", "all"], default="all")
    args = parser.parse_args()
    files = {}
    if args.platform != "windows":
        files["unix.rs"] = generate()
    if args.platform != "unix":
        for name, console in (("windows.rs", False), ("windows_console.rs", True)):
            files[name] = generate("i686", console=console)
            if files[name] != generate("x86_64", console=console):
                sys.exit(f"Windows x86 and x64 declarations diverge in {name}. Review ABI differences.")
    failed = False
    for name, generated in files.items():
        path = DEST / name
        if args.check:
            current = path.read_text()
            if current != generated:
                failed = True
                sys.stderr.writelines(difflib.unified_diff(
                    current.splitlines(True), generated.splitlines(True), name, "generated"))
        else:
            path.write_text(generated)
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
