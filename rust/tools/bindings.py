"""Regenerate the reviewed Unix and Windows bindings with bindgen 0.73.2."""
import argparse
import difflib
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
DEST = ROOT / "rust/opendoors-sys/src"


def generate(arch=None):
    flags = ["-std=c11"]
    if arch:
        triple = f"{arch}-w64-mingw32"
        sysroot = subprocess.check_output(
            [f"{triple}-gcc", "-print-sysroot"], text=True).strip()
        flags += [f"--target={arch}-w64-windows-gnu", "-isystem",
                  str(Path(sysroot).resolve() / triple / "include")]
    output = subprocess.check_output([
        "bindgen", str(ROOT / "include/OpenDoor.h"),
        "--allowlist-file", r".*OpenDoor\.h",
        "--allowlist-var", "TRUE|FALSE|P_NOWAIT|P_WAIT",
        "--blocklist-item", "DIRSEP|DIRSEP_STR",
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
        # Describe both pointer widths and WINAPI without changing C callbacks
        # or the variadic printf. Verify both generations yield the same file.
        output = re.sub(r"pub type ULONG_PTR = .*;", "pub type ULONG_PTR = usize;", output)
        if arch == "i686":
            output = output.replace('extern "stdcall"', 'extern "system"')
        else:
            output = re.sub(r'extern "C"(?= \{\n    pub fn (?!od_printf\())',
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
        files["windows.rs"] = generate("i686")
        if files["windows.rs"] != generate("x86_64"):
            sys.exit("Windows x86 and x64 declarations diverge. Review ABI differences.")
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
