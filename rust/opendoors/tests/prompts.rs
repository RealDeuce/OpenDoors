mod support;

use opendoors::{Door, Inactivity, LogMessage, Notification, PageKeys, Prompt, Result, Shutdown};
use std::{fs, time::Duration};
use support::{success, Fixture};

#[test]
fn child() -> Result<()> {
    if std::env::var_os("RUST_DOOR_SCENARIO").is_none() {
        return Ok(());
    }
    use Prompt::*;
    for (prompt, text) in [
        (TimeWarning, "oops %n"),
        (TimeWarning, "{minutes}{minutes}"),
        (Continue, &"x".repeat(256) as &str),
        (Month(0), "x"),
        (Day(7), "x"),
        (StatusCaller, "{baud}"),
        (BeforeChat, "bad\0"),
        (Log(LogMessage::Entry), "bad\n{name}"),
    ] {
        assert!(Door::builder()
            .local()
            .silent()
            .prompt(prompt, text)
            .init()
            .is_err());
    }
    let mut door = Door::builder()
        .local()
        .silent()
        .notifications()
        .log_file("custom.log")
        .prompt(Log(LogMessage::Entry), "100% %s entered {name}")
        .prompt(Log(LogMessage::ExitCode), "Exit {code}")
        .prompt(InactivityWarning, "Test café")
        .init()?;
    assert_eq!(
        door.prompt(TimeLeft)?.as_deref(),
        Some("{minutes:4} mins  ")
    );
    assert_eq!(
        door.prompt(StatusCaller)?.as_deref(),
        Some("{name} of {location} at {baud} BPS")
    );
    for p in [
        AfterChat,
        AfterShell,
        BeforeChat,
        BeforeShell,
        ChatReason,
        Continue,
        Day(6),
        Exiting,
        HangingUp,
        Help,
        Help2,
        InactivityTimeout,
        Month(12),
        NoKeyboard,
        NoResponse,
        NoSysop,
        NoTime,
        Offline,
        Paging,
        PressKey,
        SendingRip,
        StatusTop,
        StatusBottom,
        SysopNext,
        WantChat,
    ] {
        assert!(door.prompt(p)?.is_some());
        door.set_prompt(p, "100% é")?;
        assert_eq!(door.prompt(p)?.as_deref(), Some("100% é"));
    }
    door.suppress_prompt(AfterChat)?;
    assert_eq!(door.prompt(AfterChat)?, None);
    assert!(door.suppress_prompt(Exiting).is_err());
    assert!(door
        .set_prompt(TimeWarning, &format!("{{minutes}}{}", "x".repeat(74)))
        .is_err());
    door.set_prompt(TimeWarning, "{minutes} minutes 100%")?;
    door.set_prompt(StatusCaller, "{name} @ {location} ({baud})")?;
    assert_eq!(
        door.prompt(TimeWarning)?.as_deref(),
        Some("{minutes} minutes 100%")
    );
    let keys = PageKeys {
        yes: 'j',
        no: 'n',
        nonstop: '*',
    };
    door.set_page_keys(keys)?;
    assert_eq!(door.page_keys()?, keys);
    assert!(door
        .set_page_keys(PageKeys {
            yes: '💬', ..keys
        })
        .is_err());
    assert_eq!(door.page_keys()?, keys);
    door.set_inactivity(Inactivity::new(
        Duration::from_secs(5),
        Duration::from_secs(5),
    ))?;
    door.reset_inactivity()?;
    door.read_event_timeout(Duration::from_secs(2))?;
    assert!(door
        .drain_notifications()
        .contains(&Notification::TimeMessage("Test café".into())));
    door.shutdown(Shutdown {
        code: -123,
        hangup: false,
    })?;
    let log = fs::read_to_string("custom.log")?;
    assert!(log.contains("100% %s entered Sysop"), "{log}");
    assert!(log.contains("Exit -123"), "{log}");
    println!("completed");
    Ok(())
}

#[test]
fn localization() {
    success(&mut Fixture::new("prompts").command("prompts"))
}
