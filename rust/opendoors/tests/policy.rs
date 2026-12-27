#[path = "support/socket.rs"]
mod socket;
mod support;

use opendoors::{
    Door, Error, ExitLevels, ExitPolicy, Feature, PagePolicy, Paging, Result, SessionPolicy,
    Shutdown, StatusLine,
};
use std::{fs, time::Duration};
use support::{success, Fixture};

fn levels() -> ExitLevels {
    ExitLevels {
        critical: 37,
        carrier_lost: 38,
        hangup: 39,
        time_expired: 40,
        inactivity: 41,
        return_to_bbs: 42,
        normal: 43,
    }
}

#[test]
fn settings_and_exit() {
    let f = Fixture::new("policy");
    success(&mut f.command("policy"));
    success(&mut f.command("snapshot"));
    let log = fs::read_to_string(f.0.join("door.log")).unwrap();
    assert!(log.contains("errorlevel -45678"), "{log}");
    for (case, code) in [("fatal", 37), ("exit", 57), ("carrier", 38)] {
        let mut cmd = f.command(case);
        if case == "fatal" {
            cmd.env("BBSDEV_DRP", "invalid-relative-path");
        }
        let result = support::run(&mut cmd);
        assert_eq!(result.status.code(), Some(code), "{result:?}");
    }
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let policy = ExitPolicy {
        levels: Some(levels()),
        terminate_on_automatic_exit: false,
    };
    let builder = Door::builder().silent().exit_policy(policy);
    if case == "fatal" {
        let _ = builder.init();
        panic!("startup should fail");
    }
    let builder = builder
        .wildcat_companions(false)
        .drop_file_writeback(false)
        .initial_rip_clear(false);
    #[cfg(unix)]
    let builder = builder.local_stdio(false);
    if case == "snapshot" {
        let peer = socket::pair(true, "IBM437", true);
        let mut overrides = opendoors::LaunchOverrides::default();
        overrides.graphics = Some(opendoors::GraphicsMode::Rip);
        overrides.time_left = Some(Duration::from_secs(20 * 60));
        let mut door = builder
            .drop_file("door32.sys")
            .overrides(overrides)
            .hooks(opendoors::Hooks {
                before_exit: Some(Box::new(|| {
                    let info = opendoors::exit_info().unwrap();
                    assert_eq!(info.reason, opendoors::ExitReason::CarrierLost);
                    assert_eq!(info.errorlevel, 38);
                    assert_eq!(info.minutes_remaining, 60);
                    assert!(info.ansi && info.rip);
                    assert!(!info.hangup);
                })),
                ..Default::default()
            })
            .init()?;
        assert_eq!(door.writeback_info(), None);
        assert_eq!(door.writeback_info(), None);
        assert_eq!(door.exit_info(), None);
        assert_eq!(door.withheld_time()?, Duration::from_secs(40 * 60));
        drop(peer);
        for _ in 0..100 {
            if matches!(door.poll(), Err(Error::SessionEnded)) {
                let info = door.exit_info().unwrap();
                assert_eq!(info.reason, opendoors::ExitReason::CarrierLost);
                assert!(matches!(door.set_silent(false), Err(Error::SessionEnded)));
                door.finish()?;
                assert_eq!(opendoors::writeback_info().unwrap().code, 0);
                let accounting = opendoors::writeback_info().unwrap();
                assert_eq!(accounting.issue, opendoors::WritebackIssue::None);
                assert!(accounting.path.is_none());
                assert_eq!((accounting.code, accounting.system_error), (0, None));
                assert_eq!(opendoors::exit_info(), Some(info));
                println!("completed {case}");
                return Ok(());
            }
            std::thread::sleep(Duration::from_millis(10));
        }
        panic!("lost carrier did not trigger shutdown");
    }
    if case == "carrier" {
        let peer = socket::pair(true, "IBM437", true);
        let mut door = builder
            .drop_file("door32.sys")
            .exit_policy(ExitPolicy {
                terminate_on_automatic_exit: true,
                ..policy
            })
            .init()?;
        drop(peer);
        for _ in 0..100 {
            door.poll()?;
            std::thread::sleep(Duration::from_millis(10));
        }
        panic!("automatic shutdown did not terminate");
    }
    if case == "exit" {
        builder.local().init()?.exit_process(Shutdown {
            code: 57,
            hangup: false,
        });
    }
    let options = SessionPolicy {
        caller_keyboard: false,
        inactivity_suspended: true,
        full_color: true,
        full_updates: true,
        clear_on_exit: false,
        always_clear: false,
        rip_window: true,
        page: Paging {
            policy: PagePolicy::Hours,
            start_minute: 1320,
            end_minute: 360,
            beep: Duration::from_secs(7),
            status: Some(StatusLine::Alternate5),
        },
        ..Default::default()
    };
    assert!(matches!(
        Door::builder()
            .input_capacity(u16::MAX)
            .local()
            .silent()
            .init(),
        Err(Error::InvalidParameter(_))
    ));
    let mut door = builder
        .local()
        .input_capacity(32)
        .log_file("door.log")
        .logging_enabled(false)
        .graphics(opendoors::Graphics {
            ansi: true,
            avatar: true,
            rip: false,
        })
        .session_policy(options)
        .disable(Feature::TimeLimit)
        .disable(Feature::OperatorKeys)
        .disable(Feature::CarrierDetection)
        .enable(Feature::CarrierDetection)
        .init()?;
    assert!(!door.logging_enabled()?);
    door.log("suppressed")?;
    assert!(!std::path::Path::new("door.log").exists());
    door.set_logging_enabled(true)?;
    door.log("live")?;
    assert_eq!(door.exit_policy()?, policy);
    assert_eq!(door.input_capacity()?, 32);
    assert_eq!(door.withheld_time()?, Duration::ZERO);
    assert_eq!(door.last_diagnostic()?, None);
    let settings = door.launch_settings()?;
    assert!(settings.silent && settings.force_local);
    for invalid in [Duration::from_nanos(1), Duration::from_secs(1 << 32)] {
        assert!(matches!(
            door.set_door_time_limit(invalid, Duration::ZERO),
            Err(Error::InvalidParameter(_))
        ));
        assert!(matches!(
            door.set_door_time_limit(Duration::ZERO, invalid),
            Err(Error::InvalidParameter(_))
        ));
    }
    door.set_door_time_limit(Duration::from_secs(60), Duration::ZERO)?;
    door.set_door_time_limit(Duration::ZERO, Duration::ZERO)?;
    assert!(door
        .set_door_messages(Some(&"é".repeat(256)), None)
        .is_err());
    assert!(door.set_door_messages(None, Some("a\0b")).is_err());
    assert!(door
        .set_door_deadline(Duration::from_secs(1), Duration::from_millis(1))
        .is_err());
    door.set_door_messages(None, None)?;
    door.set_door_deadline(Duration::from_secs(301), Duration::from_secs(300))?;
    let budget = door.time_budget()?;
    assert!(budget.sampled_at <= door.elapsed()?);
    assert_eq!(budget.source, opendoors::TimeSource::Door);
    assert_eq!(door.time_budget()?.source, opendoors::TimeSource::Door);
    door.clear_door_deadline()?;
    door.set_silent(false)?;
    assert!(!door.launch_settings()?.silent);
    door.set_silent(true)?;
    assert_eq!(settings.log_file, std::path::PathBuf::from("door.log"));
    assert_eq!(settings.drop_file, None);
    assert_eq!(settings.max_time, None);
    assert!(door.send_file_section("missing", "absent").is_err());
    let last = door.last_diagnostic()?;
    assert!(last.is_some());
    assert_eq!(door.take_diagnostic()?, last);
    assert_eq!(door.last_diagnostic()?, None);
    door.set_encoding(opendoors::Encoding::Utf8)?;
    assert_eq!(door.terminal()?.encoding, opendoors::Encoding::Utf8);
    door.set_encoding(opendoors::Encoding::Cp437)?;
    assert_eq!(door.terminal()?.encoding, opendoors::Encoding::Cp437);
    assert_eq!(door.session_policy()?, options);
    let t = door.terminal()?;
    assert!(t.ansi && t.avatar && !t.rip);
    assert!(!door.feature_enabled(Feature::TimeLimit)?);
    assert!(door.feature_enabled(Feature::CarrierDetection)?);
    assert!(!door.feature_enabled(Feature::OperatorKeys)?);
    assert!(door.set_feature_enabled(Feature::DropFiles, true).is_err());
    door.set_feature_enabled(Feature::TimeLimit, true)?;
    assert!(door.feature_enabled(Feature::TimeLimit)?);
    assert!(!door.feature_enabled(Feature::OperatorKeys)?);
    let mut changed = options;
    changed.caller_keyboard = true;
    changed.page.start_minute = 1440;
    assert!(door.set_session_policy(changed).is_err());
    assert_eq!(door.session_policy()?, options);
    changed.page.start_minute = 0;
    changed.page.beep = Duration::from_millis(1);
    assert!(door.set_session_policy(changed).is_err());
    changed.page.beep = Duration::from_secs(0);
    changed.page.policy = PagePolicy::Never;
    changed.page.status = None;
    door.set_session_policy(changed)?;
    assert_eq!(door.session_policy()?, changed);
    door.set_exit_policy(ExitPolicy::default())?;
    assert_eq!(door.exit_policy()?, ExitPolicy::default());
    door.shutdown(Shutdown {
        code: -45678,
        hangup: false,
    })?;
    let info = opendoors::exit_info().unwrap();
    assert_eq!(info.reason, opendoors::ExitReason::Explicit);
    assert_eq!(info.errorlevel, -45678);
    assert!(info.ansi && !info.rip && !info.hangup);
    println!("completed {case}");
    Ok(())
}
