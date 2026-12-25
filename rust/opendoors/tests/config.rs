use opendoors::{Door, Encoding, EncodingErrors, Error, Inactivity, Result, TimeRemaining};
use std::ffi::OsString;
use std::time::Duration;

const MINUTE: Duration = Duration::from_secs(60);

#[test]
fn command_line_rejects_bad_options_without_exiting() {
    for mode in ["off", "ansi", "avatar", "rip"] {
        assert!(Door::builder().args(["--graphics", mode]).is_ok(), "{mode}");
    }
    assert!(Door::builder()
        .args(["--columns", "65535", "--rows", "1"])
        .is_ok());
    for argv in [
        vec!["--columns", "0"],
        vec!["--rows", "0"],
        vec!["--columns", "65536"],
        vec!["--rows", "65536"],
        vec!["-d"],
        vec!["--local", "--handle", "3"],
        vec!["--node", "-1"],
        vec!["--node", "65536"],
        vec!["-t", "1441"],
        vec!["-t", "x"],
        vec!["--unknown"],
        vec!["--drop", ""],
        vec!["--time-left", "32768"],
        vec!["--security", "65536"],
        vec!["--graphics", "bad"],
        vec!["--graphics", "on"],
        vec!["--graphics", "0"],
        vec!["--graphics", "1"],
        vec!["--graphics", "ascii"],
        vec!["--graphics", "ANSI"],
        vec!["--handle", "0"],
        vec!["--socket", "-1"],
        vec!["--socket", "18446744073709551616"],
        vec!["--socket", "12", "--handle", "13"],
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
    assert!(Door::builder().args(["--local", "--node", "3"]).is_ok());
    assert!(Door::builder()
        .args(["-d", "door.sys", "--time", "0", "--node", "65535"])
        .is_ok());
    assert!(Door::builder()
        .args(["--handle", "42", "--drop", "door.sys"])
        .is_ok());
}

#[test]
fn invalid_settings_do_not_consume_the_session() -> Result<()> {
    let mut invalid = opendoors::LaunchOverrides::default();
    invalid.rows = Some(0);
    for builder in [
        Door::builder().overrides(invalid),
        Door::builder().program("bad\0name", "v"),
        Door::builder().program("x", "v".repeat(40)),
        Door::builder().program("x".repeat(40), ""),
        Door::builder().drop_file(""),
        Door::builder().drop_file("test\0path"),
        Door::builder().max_time(Duration::MAX),
        Door::builder().max_time(MINUTE * 1441),
        Door::builder().max_time(Duration::from_secs(1)),
        Door::builder().inactivity(Inactivity::new(MINUTE, MINUTE * 2)),
        Door::builder().inactivity(Inactivity::new(Duration::from_nanos(1), Duration::ZERO)),
        Door::builder().inactivity_timeout(Duration::from_secs(32768)),
    ] {
        assert!(matches!(builder.init(), Err(Error::InvalidParameter(_))));
    }
    assert!(matches!(
        Door::builder().program("☃", "1").init(),
        Err(Error::Encoding)
    ));
    let mut overrides = opendoors::LaunchOverrides::default();
    overrides.rows = Some(43);
    overrides.graphics = Some(opendoors::GraphicsMode::Avatar);
    let mut door = Door::builder()
        .overrides(overrides)
        .graphics(opendoors::Graphics {
            ansi: false,
            avatar: false,
            rip: true,
        })
        .program("é".repeat(39), "v☃")
        .encoding_errors(EncodingErrors::Replace)
        .node(123)
        .max_time(MINUTE * 3)
        .inactivity(Inactivity::new(
            Duration::from_secs(200),
            Duration::from_secs(17),
        ))
        .args([
            OsString::from("-n"),
            "0".into(),
            "-t".into(),
            "4".into(),
            "--username".into(),
            "Grace Hopper".into(),
            "--location".into(),
            "New York".into(),
            "--bbs-name".into(),
            "Café BBS".into(),
            "--time-left".into(),
            "20".into(),
            "--security".into(),
            "65535".into(),
            "--columns".into(),
            "132".into(),
            "--rows".into(),
            "40".into(),
            "--graphics".into(),
            "off".into(),
            "--cp437-utf8".into(),
        ])?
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
    assert_eq!(door.system()?.node, 0);
    assert_eq!(door.terminal()?.encoding, Encoding::Utf8);
    let terminal = door.terminal()?;
    assert_eq!((terminal.columns, terminal.rows), (132, 43));
    assert!(terminal.ansi && terminal.avatar && !terminal.rip);
    assert_eq!(door.user()?.name, "Grace Hopper");
    assert_eq!(door.user()?.location, "New York");
    assert_eq!(door.user()?.security, 65535);
    assert_eq!(door.system()?.name, "Café BBS");
    assert_eq!(door.time_remaining()?, TimeRemaining::Finite(MINUTE * 4));
    assert_eq!(door.withheld_time()?, MINUTE * 16);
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
