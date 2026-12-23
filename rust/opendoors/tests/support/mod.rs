use std::{
    fs,
    path::PathBuf,
    process::{Command, Output, Stdio},
    time::{Duration, Instant},
};

/// An empty per-child working directory for disposable BBS files.
pub struct Fixture(pub PathBuf);

impl Fixture {
    pub fn new(name: &str) -> Self {
        let path = std::env::temp_dir().join(format!("opendoors-{}-{name}", std::process::id()));
        fs::create_dir(&path).unwrap();
        Self(path)
    }

    pub fn command(&self, case: &str) -> Command {
        let mut cmd = Command::new(std::env::current_exe().unwrap());
        cmd.args(["--exact", "child", "--nocapture"])
            .current_dir(&self.0)
            .env("RUST_DOOR_SCENARIO", case)
            .env("OPENDOORS_LOCAL_DISPLAY", "off")
            .stdin(Stdio::null())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped());
        for key in [
            "BBSDEV_DRP",
            "DOORDROP_INI",
            "TASK",
            "SBBSNNUM",
            "BBS",
            "DOOR",
            "DORINFO",
            "PCBOARD",
            "RA",
        ] {
            cmd.env_remove(key);
        }
        cmd
    }
}

impl Drop for Fixture {
    fn drop(&mut self) {
        fs::remove_dir_all(&self.0).unwrap();
    }
}

pub fn run(command: &mut Command) -> Output {
    let mut child = command.spawn().unwrap();
    let start = Instant::now();
    while child.try_wait().unwrap().is_none() {
        if start.elapsed() > Duration::from_secs(10) {
            let _ = child.kill();
            let _ = child.wait();
            panic!("{command:?} hung");
        }
        std::thread::sleep(Duration::from_millis(10));
    }
    child.wait_with_output().unwrap()
}

pub fn success(command: &mut Command) {
    let result = run(command);
    assert!(
        result.status.success() && String::from_utf8_lossy(&result.stdout).contains("completed"),
        "{command:?}: {result:?}"
    );
}
