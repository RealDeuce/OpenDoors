use opendoors::{Door, Encoding, EncodingErrors, Error, Inactivity, Result, TimeRemaining};
use std::ffi::OsString;
use std::time::Duration;

const MINUTE: Duration = Duration::from_secs(60);

#[test]
fn command_line_rejects_bad_options_without_exiting() {
    for argv in [
        vec!["-d"],
        vec!["--node", "0"],
        vec!["--node", "-1"],
        vec!["--node", "65536"],
        vec!["-t", "1441"],
        vec!["-t", "x"],
        vec!["--unknown"],
        vec!["--drop", ""],
    ] {
        assert!(matches!(
            Door::builder().args(argv),
            Err(Error::InvalidParameter(_))
        ));
    }
    assert!(matches!(
        Door::builder().args(["--help"]),
        Err(Error::HelpRequested)
    ));
    assert!(Door::builder()
        .args(["-d", "door.sys", "--time", "0", "--node", "65535"])
        .is_ok());
}

#[test]
fn invalid_settings_do_not_consume_the_session() -> Result<()> {
    for builder in [
        Door::builder().program("bad\0name", "v"),
        Door::builder().program("x", "v".repeat(40)),
        Door::builder().program("x".repeat(40), ""),
        Door::builder().drop_file(""),
        Door::builder().drop_file("test\0path"),
        Door::builder().drop_file("a".repeat(60)),
        Door::builder().max_time(Duration::MAX),
        Door::builder().max_time(MINUTE * 1441),
        Door::builder().max_time(Duration::from_secs(1)),
        Door::builder().inactivity(Inactivity::new(MINUTE, MINUTE * 2)),
        Door::builder().inactivity(Inactivity::new(Duration::from_nanos(1), Duration::ZERO)),
        Door::builder().inactivity_timeout(Duration::from_secs(32768)),
        Door::builder().node(0),
    ] {
        assert!(matches!(builder.init(), Err(Error::InvalidParameter(_))));
    }
    assert!(matches!(
        Door::builder().program("☃", "1").init(),
        Err(Error::Encoding)
    ));
    let mut door = Door::builder()
        .program("é".repeat(39), "v☃")
        .encoding_errors(EncodingErrors::Replace)
        .node(123)
        .max_time(MINUTE * 3)
        .inactivity(Inactivity::new(
            Duration::from_secs(200),
            Duration::from_secs(17),
        ))
        .args([
            OsString::from("--local"),
            "-n".into(),
            "23".into(),
            "-t".into(),
            "4".into(),
        ])?
        .encoding(Encoding::Cp437)
        .silent()
        .init()?;
    // SAFETY: Serialized, by-value reads for this sole owner. Inspect the
    // actual settings after V6 has installed its unconditional defaults.
    unsafe {
        let ptr = opendoors_sys::od_control_get();
        let name = (*ptr).od_prog_name;
        assert!(name[..39].iter().all(|b| *b as u8 == 0x82));
        assert_eq!(name[39], 0);
        let version = (*ptr).od_prog_version;
        assert_eq!(version[1], b'?' as _);
        let warning = (*ptr).od_inactive_warning;
        assert_eq!(warning, 17);
    }
    assert_eq!(door.terminal()?.encoding, Encoding::Cp437);
    assert_eq!(door.time_remaining()?, TimeRemaining::Finite(MINUTE * 4));
    assert_eq!(
        door.inactivity()?,
        Inactivity::new(Duration::from_secs(200), Duration::from_secs(17))
    );
    door.set_inactivity(Inactivity::DISABLED)?;
    assert_eq!(door.inactivity()?, Inactivity::DISABLED);
    let max = Inactivity::new(Duration::from_secs(32767), Duration::ZERO);
    door.set_inactivity(max)?;
    assert_eq!(door.inactivity()?, max);
    assert!(door
        .set_inactivity(Inactivity::new(Duration::MAX, Duration::ZERO))
        .is_err());
    assert_eq!(door.inactivity()?, max);
    for value in [
        Duration::from_millis(500),
        MINUTE * 32767,
        MINUTE * 32766,
        Duration::MAX,
    ] {
        assert!(matches!(
            door.set_time_remaining(value),
            Err(Error::InvalidParameter(_))
        ));
    }
    door.set_time_remaining(MINUTE * 6)?;
    assert_eq!(door.time_remaining()?, TimeRemaining::Finite(MINUTE * 6));
    door.finish()
}
