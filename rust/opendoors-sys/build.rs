//! An explicit SDK setting takes precedence even when Cargo unifies features.
#[cfg(feature = "bundled")]
mod bundled;
use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

fn main() {
    println!("cargo:rustc-check-cfg=cfg(opendoors_windows_dll)");
    for variable in [
        "OPENDOORS_PREFIX",
        "OPENDOORS_LINK",
        "PKG_CONFIG_PATH",
        "PKG_CONFIG_LIBDIR",
        "PKG_CONFIG_SYSROOT_DIR",
    ] {
        println!("cargo:rerun-if-env-changed={variable}");
    }
    let target = env::var("TARGET").unwrap();
    let host = env::var("HOST").unwrap();
    let windows = target.contains("-windows-");
    let msvc = target.ends_with("-msvc");
    let mac = target.ends_with("-apple-darwin");
    let valid = matches!(
        target.as_str(),
        "x86_64-unknown-freebsd"
            | "x86_64-unknown-linux-gnu"
            | "aarch64-unknown-linux-gnu"
            | "aarch64-apple-darwin"
            | "x86_64-apple-darwin"
            | "i686-pc-windows-msvc"
            | "x86_64-pc-windows-msvc"
            | "i686-pc-windows-gnu"
            | "x86_64-pc-windows-gnu"
    );
    assert!(valid, "unsupported OpenDoors target {target}");
    #[cfg(feature = "bundled")]
    if env::var_os("OPENDOORS_PREFIX").is_none() && env::var_os("OPENDOORS_LINK").is_none() {
        return bundled::compile(&target);
    }
    let mode = env::var("OPENDOORS_LINK").unwrap_or_else(|_| "shared".into());
    assert!(
        matches!(mode.as_str(), "shared" | "static"),
        "OPENDOORS_LINK must be shared or static"
    );
    let static_link = mode == "static";
    let crt_static = env::var("CARGO_CFG_TARGET_FEATURE")
        .unwrap()
        .split(',')
        .any(|s| s == "crt-static");
    let mt = static_link && msvc && crt_static;
    let variant = if mt { "static-mt" } else { &mode };
    let package = format!("opendoors-{variant}");
    let pc = find_metadata(&package, &target, &host, windows);
    let text = read(&pc);
    let value = |key: &str| {
        text.lines()
            .find_map(|line| line.strip_prefix(key))
            .unwrap_or_else(|| panic!("missing {key} in {}", pc.display()))
            .trim()
    };
    // Interpret only the metadata emitted by cmake/opendoors.pc.in, keeping
    // paths with spaces intact. Never search a second SDK for a missing file.
    let prefix = value("prefix=").replace("${pcfiledir}", pc.parent().unwrap().to_str().unwrap());
    let libdir = PathBuf::from(value("libdir=").replace("${prefix}", &prefix));
    let includedir = PathBuf::from(value("includedir=").replace("${prefix}", &prefix));
    let root = env::var_os("OPENDOORS_PREFIX")
        .map(PathBuf::from)
        .unwrap_or_else(|| prefix.into());
    let root = root.canonicalize().expect("missing SDK prefix");
    let check_root = |path: &Path| {
        let canonical = path
            .canonicalize()
            .unwrap_or_else(|e| panic!("{}: {e}", path.display()));
        assert!(
            canonical.starts_with(&root),
            "{} outside OPENDOORS_PREFIX {}",
            path.display(),
            root.display()
        );
    };
    check_root(&pc);
    check_root(&includedir.join("OpenDoor.h"));
    let version_file = libdir.join("cmake/OpenDoors/OpenDoorsConfigVersion.cmake");
    if version_file.is_file() {
        check_root(&version_file);
        // CMake's SameMinorVersion template records the installed pointer size.
        let cmake = read(&version_file);
        if let Some(size) = cmake
            .split_once("CMAKE_SIZEOF_VOID_P STREQUAL \"")
            .and_then(|(_, rest)| rest.split_once('"'))
            .and_then(|(size, _)| size.parse::<u32>().ok())
        {
            assert_eq!(
                size * 8,
                env::var("CARGO_CFG_TARGET_POINTER_WIDTH")
                    .unwrap()
                    .parse::<u32>()
                    .unwrap(),
                "SDK pointer width differs from {target}"
            );
        }
    }
    let header = read(&includedir.join("OpenDoor.h"));
    let version = header
        .lines()
        .find_map(|line| line.strip_prefix("#define OD_VERSION "));
    let version =
        version.and_then(|v| u32::from_str_radix(v.trim().trim_start_matches("0x"), 16).ok());
    assert!(
        matches!(version, Some(0x640..=0x64f)) && value("Version:").starts_with("6.4."),
        "expected OpenDoors 6.4 OD_VERSION in {}",
        includedir.display()
    );

    assert_eq!(
        value("Version:"),
        format!("6.4.{}", version.unwrap() & 0xf),
        "OpenDoors header and metadata versions differ"
    );

    for name in REQUIRED_SYMBOLS {
        assert!(
            header
                .lines()
                .any(|line| line.starts_with("ODAPIDEF ") && line.contains(&format!(" {name}("))),
            "missing declaration {name} in {}. Rebuild the 6.4 SDK or use bundled OpenDoors",
            includedir.join("OpenDoor.h").display()
        );
    }

    let mut libs = value("Libs:").split_whitespace();
    assert_eq!(
        libs.next(),
        Some("-L${libdir}"),
        "unrecognized OpenDoors library path"
    );
    let name = match (windows, static_link, mt) {
        (false, _, _) => "ODoors",
        (true, false, _) => "ODoorW",
        (true, true, false) => "ODoors-static",
        (true, true, true) => "ODoors-static-mt",
    };
    // Older Unix SDKs used the same -l flag for both variants. Cargo
    // selects the archive explicitly below for either metadata format.
    let library_flag = libs.next().unwrap_or_default();
    assert!(
        library_flag.strip_prefix("-l") == Some(name)
            || (!windows && static_link && library_flag == "${libdir}/libODoors.a"),
        "wrong SDK link mode"
    );
    let filename = if msvc {
        format!("{name}.lib")
    } else {
        let suffix = if static_link {
            "a"
        } else if windows {
            "dll.a"
        } else if mac {
            "dylib"
        } else {
            "so"
        };
        format!("lib{name}.{suffix}")
    };
    let library = libdir.join(filename);
    assert!(
        library.is_file(),
        "missing library {} for {target}",
        library.display()
    );
    check_root(&library);
    println!("cargo:rerun-if-changed={}", library.display());
    println!("cargo:rustc-link-search=native={}", libdir.display());
    let kind = if static_link { "static" } else { "dylib" };
    let mut link = vec![format!("{kind}={name}")];
    while let Some(flag) = libs.next() {
        if let Some(lib) = flag.strip_prefix("-l") {
            link.push(lib.to_owned());
        } else if flag == "-pthread" {
            link.push("pthread".to_owned());
        } else if flag == "-framework" && mac {
            link.push(format!(
                "framework={}",
                libs.next().expect("missing framework")
            ));
        } else {
            panic!("unexpected library flag {flag} in {}", pc.display());
        }
    }
    check_symbols(&target, &library, &link, windows && !static_link);
    for arg in link {
        println!("cargo:rustc-link-lib={arg}");
    }
}

const REQUIRED_SYMBOLS: &[&str] = &[
    "od_set_dropfile_path",
    "od_get_dropfile_path",
    "od_get_writeback_error",
    "od_get_writeback_info",
    "od_check_wildcat",
    "od_get_exit_info",
    "od_set_silent",
    "od_set_door_time_limit",
    "od_is_stream_socket",
    "od_can_page",
    "od_page_chunk",
    "od_select",
    "od_pause",
    "od_poll_input",
    "od_canvas_present",
    "od_canvas_present_at",
    "od_canvas_capabilities",
    "od_canvas_invalidate",
    "od_canvas_put",
    "od_canvas_free",
    "od_canvas_create",
    "od_terminal_poll",
    "od_terminal_size",
    "od_terminal_close",
    "od_terminal_open",
    "od_lock_file_ex",
    "od_screen_generation",
    "od_physical_size",
    "od_select_page",
    "od_fit_utf8",
    "od_print_batch",
    "od_finish_page",
    "od_effective_time",
    "od_get_launch_info",
    "od_get_launch_info_ex",
    "od_local_stdio_compatible",
    "od_sample_time",
    "od_set_door_messages",
    "od_clear_door_deadline",
    "od_set_door_deadline",
    "od_get_input_time",
    "od_get_geometry",
    "od_terminal_fits",
    "od_display_name",
    "od_fit_text",
    "od_write_literal",
    "od_supports_cursor",
    "od_supports_color",
    "od_init_from",
    "od_free_dropfile",
    "od_inspect_dropfile",
    "od_get_dropfile_source",
    "od_get_dropfile_transport",
    "od_set_input_pending",
    "od_try_set_cursor",
    "od_inspect_dropfile_detailed",
    "od_inspect_dropfile_ex",
    "od_unlock_file",
    "od_lock_file",
    "od_read_integer",
    "od_read_integer_styled",
    "od_read_prompt",
    "od_set_overrides",
    "od_send",
    "od_reset_inactivity",
    "od_enable_unsolicited_output",
    "od_set_telnet_binary_fallback",
    "od_get_telnet_binary",
];

// Verify the startup and transport symbols against the actual link inputs. Never run
// the target binary (including for a native build).
fn check_symbols(target: &str, library: &Path, libs: &[String], windows_dll: bool) {
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let bindings = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap()).join("src/lib.rs");
    println!("cargo:rerun-if-changed=src");
    let probe = out.join("opendoors_symbols.rs");
    let mut source = format!("#![allow(dead_code)]\n#[path={bindings:?}] mod raw;\nfn main() {{\n");
    for name in REQUIRED_SYMBOLS {
        source.push_str(&format!(
            "std::hint::black_box(raw::{name} as *const ());\n"
        ));
    }
    source.push_str("std::hint::black_box(std::ptr::addr_of_mut!(raw::od_control));\n}");
    fs::write(&probe, source).expect("cannot write SDK link check");
    let mut cmd = Command::new(env::var_os("RUSTC").unwrap());
    cmd.current_dir(&out)
        .arg(&probe)
        .args(["--edition=2021", "--target", target]);
    if windows_dll {
        println!("cargo:rustc-cfg=opendoors_windows_dll");
        cmd.args(["--cfg", "opendoors_windows_dll"]);
    }
    if let Some(linker) = env::var_os("RUSTC_LINKER") {
        let mut flag = std::ffi::OsString::from("linker=");
        flag.push(linker);
        cmd.arg("-C").arg(flag);
    }
    if let Ok(flags) = env::var("CARGO_ENCODED_RUSTFLAGS") {
        cmd.args(flags.split('\x1f').filter(|s| !s.is_empty()));
    }
    let (opendoors, system_libs) = libs.split_first().unwrap();
    if opendoors.starts_with("static=") && !target.contains("-windows-") {
        // macOS can resolve -lODoors to the adjacent dylib even for a
        // static probe. Check the exact archive selected by the SDK.
        cmd.arg("-C").arg(format!("link-arg={}", library.display()));
    } else {
        cmd.arg("-L")
            .arg(format!("native={}", library.parent().unwrap().display()))
            .arg("-l")
            .arg(opendoors);
    }
    for lib in system_libs {
        cmd.arg("-l").arg(lib);
    }
    let result = cmd
        .output()
        .expect("cannot invoke rustc for SDK link check");
    assert!(result.status.success(),
        "cannot link required OpenDoors startup and transport symbols {REQUIRED_SYMBOLS:?} for {target} in {}. Check the target linker and rebuild the 6.4 SDK or use bundled OpenDoors.\n{}",
        library.display(), String::from_utf8_lossy(&result.stderr));
}

fn find_metadata(package: &str, target: &str, host: &str, windows: bool) -> PathBuf {
    match env::var_os("OPENDOORS_PREFIX") {
        Some(prefix) => {
            let root = PathBuf::from(prefix);
            assert!(root.is_absolute(), "OPENDOORS_PREFIX must be absolute");
            let mut found = ["lib", "lib64"]
                .into_iter()
                .map(|dir| {
                    root.join(dir)
                        .join("pkgconfig")
                        .join(format!("{package}.pc"))
                })
                .filter(|path| path.is_file());
            let path = found.next().unwrap_or_else(|| {
                panic!(
                    "OPENDOORS_PREFIX={} has no {package}.pc in lib/pkgconfig or lib64/pkgconfig",
                    root.display()
                )
            });
            assert!(
                found.next().is_none(),
                "ambiguous OPENDOORS_PREFIX, both lib and lib64 contain {package}.pc"
            );
            path
        }
        None => {
            assert!(
                host == target && !windows,
                "set OPENDOORS_PREFIX to the {target} SDK"
            );
            let output = Command::new("pkg-config")
                .args(["--variable=pcfiledir", package])
                .output()
                .expect("set OPENDOORS_PREFIX or provide pkg-config");
            assert!(
                output.status.success(),
                "cannot find {package} via pkg-config, set OPENDOORS_PREFIX"
            );
            let dir = String::from_utf8(output.stdout).unwrap();
            Path::new(dir.trim().replace("\\ ", " ").as_str()).join(format!("{package}.pc"))
        }
    }
}

fn read(path: &Path) -> String {
    println!("cargo:rerun-if-changed={}", path.display());
    fs::read_to_string(path).unwrap_or_else(|e| panic!("cannot read {}: {e}", path.display()))
}
