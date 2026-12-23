mod support;

use opendoors::{Door, DoorBuilder, Error, Program, Result};
use std::{env, fs, path::Path, time::Duration};
use support::{success, Fixture};

const TRICKY: &str = "two words \\\"quoted\" trailing\\";

#[test]
fn worker() {
    let Some(file) = env::var_os("OD_PROGRAM_OUTPUT") else {
        return;
    };
    let args = env::args().collect::<Vec<_>>();
    assert_eq!(args.last().unwrap(), TRICKY);
    assert!(!args.iter().any(|s| s == "bad quoting"));
    assert!(env::var_os("RUST_DOOR_SCENARIO").is_none());
    fs::write(file, "worker complete").unwrap();
    std::process::exit(23);
}

// The worker is this test executable, which needs the private SDK's
// loader path in shared mode even with a replacement environment.
fn worker_env(output: &str) -> Vec<(std::ffi::OsString, std::ffi::OsString)> {
    let mut vars = vec![("OD_PROGRAM_OUTPUT".into(), output.into())];
    for key in ["LD_LIBRARY_PATH", "DYLD_LIBRARY_PATH", "PATH", "SystemRoot"] {
        if let Some(value) = env::var_os(key) {
            vars.push((key.into(), value));
        }
    }
    vars
}

#[test]
fn child() -> Result<()> {
    if env::var_os("RUST_DOOR_SCENARIO").is_none() {
        return Ok(());
    }
    let bytes = b"-name \"Jane Doe\"\t-end";
    eprintln!("split command line before initialization");
    let split = DoorBuilder::split_command_line(bytes)?;
    #[cfg(unix)]
    assert_eq!(
        split,
        [b"".as_slice(), b"-name", b"\"Jane", b"Doe\"", b"-end"]
    );
    #[cfg(windows)]
    assert_eq!(&split[1..], [b"-name".as_slice(), b"Jane Doe", b"-end"]);
    assert!(DoorBuilder::split_command_line(b"x\0").is_err());
    assert_eq!(DoorBuilder::split_command_line(b"")?.len(), 1);
    eprintln!("initialize local session");
    let mut door = Door::builder().local().silent().init()?;
    assert_eq!(door.split_command_line(bytes)?, split);
    assert!(matches!(
        DoorBuilder::split_command_line(b"x"),
        Err(Error::AlreadyInitialized)
    ));
    eprintln!("split long command line");
    assert_eq!(door.split_command_line(b"a ".repeat(4200))?.len(), 4096);
    door.set_spawn_freeze_time(true)?;
    assert!(door.spawn_freeze_time()?);
    door.set_spawn_freeze_time(false)?;
    assert!(!door.spawn_freeze_time()?);
    eprintln!("spawn and wait");
    let program = Program::new(env::current_exe()?)
        .arg0("worker")
        .args(["--exact", "worker", "--skip"])
        .arg(TRICKY);
    assert_eq!(
        door.run_program(&program.clone().environment(worker_env("wait")))?,
        23
    );
    assert_eq!(fs::read_to_string("wait")?, "worker complete");
    eprintln!("spawn without waiting");
    door.launch_program(&program.environment(worker_env("nowait")))?;
    for _ in 0..100 {
        if fs::read_to_string("nowait")
            .as_deref()
            .is_ok_and(|x| x == "worker complete")
        {
            break;
        }
        door.sleep(Duration::from_millis(20))?;
    }
    assert_eq!(fs::read_to_string("nowait")?, "worker complete");
    eprintln!("check invalid programs");
    assert!(Path::new("wait").is_file());
    assert!(door
        .run_program(&Program::new("no-such-opendoors-program"))
        .is_err());
    assert!(door
        .launch_program(&Program::new("no-such-opendoors-program"))
        .is_err());
    assert!(door.run_program(&Program::new("bad\0")).is_err());
    assert!(door
        .run_program(&Program::new("unused").environment([("a=b", "c")]))
        .is_err());
    eprintln!("run shell command");
    #[cfg(unix)]
    {
        assert_eq!(
            door.run_program(&Program::new("sh").args(["-c", "exit 42"]))?,
            42
        );
        door.run_command("exit 23")?;
        assert!(door.run_command("exit 127").is_err());
    }
    #[cfg(windows)]
    door.run_command("cmd.exe /c exit 23")?;
    assert!(door.run_command("a\0b").is_err());
    eprintln!("finish session");
    door.finish()?;
    println!("completed");
    Ok(())
}

#[test]
fn programs_and_tokenization() {
    success(&mut Fixture::new("programs").command("programs"));
}
