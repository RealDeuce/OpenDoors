mod support;
use opendoors::{
    Door, Error, LegacySettings, ProgramInfo, Result, WindowIcon, WindowOptions, WindowShow,
};
use std::{path::PathBuf, time::Duration};

#[test]
fn child() -> Result<()> {
    if std::env::var_os("RUST_DOOR_SCENARIO").is_none() {
        return Ok(());
    }
    let window = WindowOptions {
        show: WindowShow::Minimized,
        icon: Some(WindowIcon::Information),
    };
    if cfg!(unix) {
        assert!(matches!(
            Door::builder().window(window.clone()).init(),
            Err(Error::Unsupported(_))
        ));
    } else {
        assert!(matches!(
            Door::builder()
                .window(WindowOptions {
                    icon: Some(WindowIcon::Resource(0)),
                    ..Default::default()
                })
                .init(),
            Err(Error::InvalidParameter(_))
        ));
    }
    assert!(matches!(
        Door::builder().copyright("a".repeat(40)).init(),
        Err(Error::InvalidParameter(_))
    ));
    let mut legacy = LegacySettings {
        registration_name: "René".into(),
        registration_key: 0xffee1234,
        no_copyright: true,
        max_key_latency: Duration::from_millis(u32::MAX.into()),
        swapping_disabled: true,
        no_ems: true,
        swap_path: Some(PathBuf::from("swap dir")),
    };
    let mut invalid = legacy.clone();
    invalid.max_key_latency += Duration::from_nanos(1);
    assert!(matches!(
        Door::builder().legacy(invalid).init(),
        Err(Error::InvalidParameter(_))
    ));
    let mut builder = Door::builder()
        .program("Démo", "2")
        .copyright("2026")
        .local()
        .silent()
        .legacy(legacy.clone());
    if cfg!(windows) {
        builder = builder.window(window.clone());
    }
    let mut door = builder.init()?;
    assert_eq!(
        door.program_info()?,
        ProgramInfo {
            name: "Démo".into(),
            version: "2".into(),
            copyright: "2026".into()
        }
    );
    if cfg!(windows) {
        assert_eq!(door.window_options()?, window)
    } else {
        assert!(matches!(door.window_options(), Err(Error::Unsupported(_))))
    }
    assert_eq!(door.legacy()?, legacy);
    legacy.registration_name = "a".repeat(36);
    assert!(door.set_legacy(&legacy).is_err());
    assert_eq!(door.legacy()?.registration_name, "René");
    legacy.registration_name = "a".repeat(35);
    legacy.swap_path = None;
    legacy.swapping_disabled = false;
    door.set_legacy(&legacy)?;
    assert_eq!(door.legacy()?, legacy);
    door.finish()?;
    println!("completed");
    Ok(())
}

#[test]
fn header_version() {
    assert_eq!(opendoors::HEADER_VERSION, (6, 4, 0));
}

#[test]
fn application_settings() {
    let fixture = support::Fixture::new("metadata");
    support::success(&mut fixture.command("metadata"));
}
