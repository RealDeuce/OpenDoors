//! Static bundled build. The release staging tool copies the native inputs
//! into the crate, while path and Git dependencies use the canonical tree.
use std::env;
use std::path::{Path, PathBuf};
use std::process::Command;

// Checked against src/CMakeLists.txt by tools/test_bundled.py.
const COMMON: &str = "ODAuto.c ODBitmap.c ODBlock.c ODCanvas.c ODCFile.c ODCmdLn.c ODCom.c
    ODCore.c ODDrBox.c ODDrop.c ODEdit.c ODEdStr.c ODEmu.c ODFormat.c ODFmtFB.c
    ODGetIn.c ODGraph.c ODInEx1.c ODInEx2.c ODInQue.c ODKrnl.c ODList.c
    ODLog.c ODMulti.c ODPlat.c ODPCB.c ODPopup.c ODPrntf.c ODRA.c ODRsv.c
    ODSafe.c ODScrn.c ODSpawn.c ODStand.c ODStat.c ODStr.c ODSync.c ODTerm.c ODUtil.c
    ODWCat.c ODWin.c";
const WINDOWS: &str = "ODConsole.c ODFrame.c ODRes.rc";
const WINDOWS_LIBS: &str = "ws2_32 user32 gdi32 advapi32 shell32 uuid comctl32";

pub fn compile(target: &str) {
    let root = if Path::new("native").is_dir() {
        Path::new("native")
    } else {
        Path::new("../..")
    };
    let version = std::fs::read_to_string(root.join("VERSION"))
        .expect("missing native sources: prepare release archives with rust/tools/stage.py");
    assert_eq!(
        version.trim(),
        env!("CARGO_PKG_VERSION"),
        "native source version mismatch"
    );
    for path in ["VERSION", "src", "include", "third_party/trio"] {
        println!("cargo:rerun-if-changed={}", root.join(path).display());
    }
    let src = root.join("src");
    let mut build = cc::Build::new();
    // All supported modern targets supply inttypes.h and C99 vsnprintf.
    build
        .include(root)
        .include(&src)
        .include(root.join("include"))
        .define("HAS_INTTYPES_H", None)
        .define("OPENDOORS_HAVE_VSNPRINTF", "1")
        .files(COMMON.split_whitespace().map(|file| src.join(file)));
    if target.contains("-windows-") {
        build.define("OD_WIN32_STATIC", None);
        for file in WINDOWS.split_whitespace() {
            if file.ends_with(".rc") {
                build.object(resource(target, &src, file));
            } else {
                build.file(src.join(file));
            }
        }
    } else {
        build.flag_if_supported("-fvisibility=hidden");
        if target.ends_with("-apple-darwin") {
            build.define("__unix__", None);
        }
    }
    #[cfg(feature = "local-display")]
    {
        let profile = root.join("tools/local-display/bundled");
        let windows = target.contains("-windows-");
        let x11 = !windows && !target.ends_with("-apple-darwin");
        let platform = if windows { "windows" } else { "unix" };
        for path in [&profile, &root.join("third_party/st_console")] {
            println!("cargo:rerun-if-changed={}", path.display());
        }
        for dir in std::fs::read_to_string(profile.join("includes.txt"))
            .unwrap()
            .lines()
        {
            build.include(root.join(dir));
        }
        for line in std::fs::read_to_string(profile.join("sources.txt"))
            .unwrap()
            .lines()
        {
            let (os, path) = line.split_once(' ').unwrap();
            if os == "common" || os == platform || (os == "x11" && x11) {
                build.file(root.join(path));
            }
        }
        if target.ends_with("-msvc") {
            build
                .std("c17")
                .flag("/U__STDC_NO_ATOMICS__")
                .flag("/experimental:c11atomics");
        } else {
            build.std("gnu17");
        }
        if windows {
            build.define("OD_WINDOWS_LOCAL_DISPLAY", "1");
        } else {
            build.define("OD_UNIX_LOCAL_DISPLAY", "1");
            if target.ends_with("-freebsd") {
                build.include("/usr/local/include");
            } else if target.contains("-linux-") {
                build.define("_GNU_SOURCE", None);
                println!("cargo:rustc-link-lib=dl");
                println!("cargo:rustc-link-lib=rt");
            }
        }
    }
    build.compile("ODoors");
    if target.contains("-windows-") {
        for name in WINDOWS_LIBS.split_whitespace() {
            println!("cargo:rustc-link-lib={name}");
        }
    }
}

// The resource script refers to its bitmaps and icons by relative name.
fn resource(target: &str, src: &Path, file: &str) -> PathBuf {
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let run = |command: &mut Command| {
        let status = command
            .current_dir(src)
            .status()
            .unwrap_or_else(|err| panic!("cannot run {command:?} for {target}: {err}"));
        assert!(
            status.success(),
            "{command:?} failed for {target}: {status}"
        );
    };
    if target.ends_with("-msvc") {
        let tool = |name: &str| {
            cc::windows_registry::find(target, name).unwrap_or_else(|| Command::new(name))
        };
        let res = out.join("ODRes.res");
        let obj = out.join("ODRes.obj");
        run(tool("rc.exe").args(["/nologo", "/fo"]).arg(&res).arg(file));
        let machine = if target.starts_with("i686-") {
            "X86"
        } else {
            "X64"
        };
        run(tool("cvtres.exe")
            .arg("/nologo")
            .arg(format!("/machine:{machine}"))
            .arg(format!("/out:{}", obj.display()))
            .arg(res));
        obj
    } else {
        let obj = out.join("ODRes.o");
        println!("cargo:rerun-if-env-changed=WINDRES");
        let name = env::var_os("WINDRES").unwrap_or_else(|| {
            if env::var("HOST").unwrap() == target {
                "windres".into()
            } else {
                format!("{}-w64-mingw32-windres", target.split('-').next().unwrap()).into()
            }
        });
        run(Command::new(name)
            .args(["-O", "coff", "-i", file, "-o"])
            .arg(&obj));
        obj
    }
}
