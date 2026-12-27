#[path = "support/socket.rs"]
mod socket;
mod support;
use opendoors::{Door, Error, Inactivity, Notification, Result};
use std::{
    fs,
    io::Write,
    panic::{catch_unwind, AssertUnwindSafe},
    time::Duration,
};
use support::{success, Fixture};

unsafe extern "C" fn nested() {
    // SAFETY: Runs synchronously on the native application thread. Use
    // the installed callbacks, with no Rust references to native state.
    unsafe {
        let p = std::ptr::addr_of_mut!(opendoors_sys::od_control);
        (*p).od_ker_exec = None;
        if let Some(before) = (*p).od_cbefore_chat {
            before()
        }
        if let Some(after) = (*p).od_cafter_chat {
            after()
        }
        opendoors_sys::od_exit(23, 0);
    }
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent();
    let limit = Duration::from_secs(2);
    match case.as_str() {
        "notify" => {
            let mut d = builder.local().notifications().init()?;
            match opendoors::LocalTerminal::open() {
                Err(Error::AlreadyInitialized) => (),
                Ok(mut t) => {
                    let _ = t.size();
                    let _ = t.poll();
                    t.close()?;
                    panic!("overlapping terminal")
                }
                Err(e) => return Err(e),
            }
            // SAFETY: No concurrent API access, callbacks are registered
            // for this process and only invoked within their native lifetime.
            unsafe {
                let p = opendoors_sys::od_control_get();
                let start = (*p).od_cbefore_chat.unwrap();
                let stop = (*p).od_cafter_chat.unwrap();
                for _ in 0..17 {
                    start();
                    stop();
                }
                (*p).od_ker_exec = Some(nested);
            }
            let events = d.drain_notifications();
            assert_eq!(events.len(), 33);
            assert_eq!(events[0], Notification::ChatStarted);
            assert_eq!(events[31], Notification::ChatEnded);
            assert_eq!(events[32], Notification::Overflow(2));
            assert!(matches!(
                d.read_event_timeout(limit),
                Err(Error::SessionEnded)
            ));
            let events = d.drain_notifications();
            assert_eq!(
                events,
                [
                    Notification::ChatStarted,
                    Notification::ChatEnded,
                    Notification::SessionEnding
                ]
            );
            assert!(d.drain_notifications().is_empty());
            assert!(matches!(d.poll(), Err(Error::SessionEnded)));
            d.finish()?;
        }
        "warning" => {
            let mut d = builder
                .local()
                .notifications()
                .inactivity(Inactivity::new(
                    Duration::from_secs(5),
                    Duration::from_secs(5),
                ))
                .init()?;
            d.reset_inactivity()?;
            assert!(d.read_event_timeout(limit)?.is_none());
            let events = d.drain_notifications();
            assert!(
                matches!(&events[..],[Notification::TimeMessage(text)] if text.contains("Inactivity")),
                "{events:?}"
            );
            assert!(d.drain_notifications().is_empty());
            d.finish()?;
        }
        "deferred" => {
            let mut d = builder.local().deferred_log_file("later.log").init()?;
            assert!(!std::path::Path::new("later.log").exists());
            assert!(d.logging_enabled()?);
            d.set_logging_enabled(false)?;
            d.open_log()?;
            d.log("silenced")?;
            assert!(!std::path::Path::new("later.log").exists());
            d.set_logging_enabled(true)?;
            d.open_log()?;
            let start = fs::read("later.log")?;
            assert!(!start.is_empty());
            d.open_log()?;
            assert_eq!(fs::read("later.log")?, start);
            d.log("published")?;
            d.set_logging_enabled(false)?;
            d.log("silent again")?;
            d.finish()?;
            let log = fs::read_to_string("later.log")?;
            assert!(log.contains("published") && !log.contains("silen"));
        }
        "lazy" => {
            let mut d = builder.local().deferred_log_file("lazy.log").init()?;
            d.log("first entry")?;
            assert!(fs::read_to_string("lazy.log")?.contains("first entry"));
            d.finish()?;
        }
        "chat" => {
            let mut d = builder.local().notifications().init()?;
            // SAFETY: The native pre-chat hook may cancel chat. No
            // references to the control block escape the synchronous hook.
            unsafe extern "C" fn cancel() {
                // SAFETY: One scalar write in the native callback.
                unsafe {
                    (*opendoors_sys::od_control_get()).od_chat_active = 0;
                }
            }
            // SAFETY: This isolated process owns the idle session.
            unsafe {
                (*opendoors_sys::od_control_get()).od_cbefore_chat = Some(cancel);
            }
            d.chat()?;
            assert!(!d.chat_active()?);
            d.finish()?;
        }
        "menu" => {
            use opendoors::{MenuResult, MenuWait};
            let mut peer = socket::pair(false, "UTF-8", true);
            let mut d = builder.log_file("session.log").init()?;
            assert!(d.log("bad\nmessage").is_err());
            d.log("Vote recorded 100%")?;
            assert!(d.menu("menu", "").is_err());
            assert_eq!(d.menu("menu", "AB")?, None);
            fs::write("menu.ans", "choice")?;
            assert!(d.hotkey_menu("menu", b"", MenuWait::Wait).is_err());
            assert!(d
                .hotkey_menu("menu", b"Y\0", MenuWait::DuringDisplay)
                .is_err());
            assert_eq!(
                d.hotkey_menu("missing", b"Y", MenuWait::DuringDisplay)?,
                MenuResult::Missing
            );
            assert_eq!(
                d.hotkey_menu("menu", b"Q\r", MenuWait::DuringDisplay)?,
                MenuResult::Displayed
            );
            peer.write_all(b"\r\x90")?;
            assert_eq!(
                d.hotkey_menu("menu", b"Q\r", MenuWait::Wait)?,
                MenuResult::Selected(b'\r')
            );
            assert_eq!(
                d.hotkey_menu("menu", b"\x90", MenuWait::Wait)?,
                MenuResult::Selected(0x90)
            );
            peer.write_all(b"b")?;
            assert_eq!(d.menu("menu", "AB")?, Some('B'));
            peer.write_all(b"\r")?;
            d.can_page()?;
            d.page_sysop()?;
            peer.write_all(b"\xc3")?;
            assert!(d.read_event_timeout(Duration::from_millis(30))?.is_none());
            assert!(matches!(d.menu("menu", "AB"), Err(Error::Unsupported(_))));
            assert!(matches!(d.page_sysop(), Err(Error::Unsupported(_))));
            assert!(matches!(d.chat(), Err(Error::Unsupported(_))));
            peer.write_all(b"\xa9")?;
            assert_eq!(d.read_key()?, opendoors::Key::Char('é'));
            d.finish()?;
            let log = fs::read_to_string("session.log")?;
            assert_eq!(log.matches("Vote recorded 100%").count(), 1);
            assert!(!log.contains("bad"));
        }
        "holder" | "contender" => {
            let first = case == "holder";
            // Native local sessions share the single Local identity,
            // even when given different node numbers.
            let _peer = socket::pair(true, "IBM437", true);
            let path = "door32.sys";
            let record = fs::read_to_string("door32.sys")?;
            fs::write(
                path,
                format!(
                    "{}{}\n",
                    record.strip_suffix("3\n").unwrap(),
                    if first { 1 } else { 2 }
                ),
            )?;
            let mut d = builder.drop_file(path).registry("VOTE.SYN").init()?;
            if first {
                d.with_reservation("VoteUsers", limit, || {
                    fs::write("ready", "")?;
                    wait_for("release");
                    Ok(())
                })?;
            } else {
                for name in ["", "bad\n", "é", "12345678901234567890123456789012"] {
                    assert!(matches!(
                        d.with_reservation(name, limit, || Ok(())),
                        Err(Error::InvalidParameter(_))
                    ));
                }
                for delay in [Duration::ZERO, Duration::from_millis(35)] {
                    assert!(matches!(
                        d.with_reservation::<()>("VoteUsers", delay, || panic!("double grant")),
                        Err(Error::Timeout)
                    ));
                }
                assert_eq!(
                    d.with_reservation("VoteQuestions", Duration::ZERO, || Ok(9))?,
                    9
                );
                use opendoors::ReservationStatus::{Acquired, Pending};
                {
                    let mut ticket = d.request_reservation("VoteUsers")?;
                    assert_eq!(ticket.poll()?, Pending);
                    assert_eq!(ticket.wait_timeout(Duration::from_millis(20))?, Pending);
                    assert_eq!(ticket.wait_until(Duration::ZERO)?, Pending);
                    assert!(ticket.wait_until(Duration::MAX).is_err());
                    assert!(ticket.wait_timeout(Duration::MAX).is_err());
                    ticket.end()?;
                }
                drop(d.request_reservation("VoteUsers")?);
                {
                    let mut ticket = d.request_reservation("VoteUsers")?;
                    let deadline = ticket.door().elapsed()? + limit;
                    assert_eq!(ticket.poll()?, Pending);
                    fs::write("release", "")?;
                    assert_eq!(ticket.wait_until(deadline)?, Acquired);
                    assert_eq!(ticket.wait_until(Duration::ZERO)?, Acquired);
                    ticket.end()?;
                }
                {
                    let mut ticket = d.request_reservation("VoteUsers")?;
                    ticket.wait()?;
                    assert_eq!(ticket.poll()?, Acquired);
                }
                let early =
                    d.with_reservation("VoteUsers", limit, || Err::<(), _>(Error::Encoding));
                assert!(matches!(early, Err(Error::Encoding)));
                let unwind = catch_unwind(AssertUnwindSafe(|| {
                    d.with_reservation::<()>("VoteUsers", limit, || panic!("intentional"))
                }));
                assert!(unwind.is_err());
                d.with_reservation("VoteUsers", limit, || Ok(()))?;
            }
            d.finish()?;
        }
        "release" => {
            let mut d = builder.local().registry("VOTE.SYN").init()?;
            let result = d.with_reservation("VoteUsers", limit, || {
                // SAFETY: In this isolated child remove the one live ticket
                // early, forcing the wrapper's release call to fail.
                assert_ne!(unsafe { opendoors_sys::od_reserve_end() }, 0);
                Err::<(), _>(Error::Encoding)
            });
            assert!(
                matches!(result,Err(Error::Cleanup{application,cleanup}) if matches!(*application,Error::Encoding)&&matches!(*cleanup,Error::InvalidParameter("release reservation")))
            );
            d.finish()?;
        }
        "disconnect" => {
            let peer = socket::pair(false, "IBM437", true);
            let mut d = builder.notifications().init()?;
            drop(peer);
            for _ in 0..100 {
                if d.connection()? == opendoors::Connection::Disconnected {
                    break;
                }
                std::thread::sleep(Duration::from_millis(5));
            }
            assert_eq!(d.connection()?, opendoors::Connection::Disconnected);
            assert_eq!(d.drain_notifications(), [Notification::Disconnected]);
            d.finish()?;
        }
        "missing-log" => {
            let result = builder
                .local()
                .log_file("absent/session.log")
                .run(|_| Ok(()));
            let Err(Error::Io(error)) = result else {
                panic!("expected a log I/O diagnostic, got {result:?}");
            };
            assert!(error.to_string().contains("absent/session.log"));
            #[cfg(unix)]
            assert_eq!(error.kind(), std::io::ErrorKind::NotFound);
        }
        "defaults" => {
            assert!(Door::builder().log_file("x".repeat(80)).init().is_err());
            assert!(Door::builder().registry("a\0").init().is_err());
            let mut d = builder.local().init()?;
            // SAFETY: By-value inspection while the sole session is idle.
            unsafe {
                let p = opendoors_sys::od_control_get();
                let time_message = (*p).od_time_msg_func;
                let before_chat = (*p).od_cbefore_chat;
                assert!(time_message.is_none());
                assert!(before_chat.is_none());
            }
            assert!(d.log("disabled").is_err());
            assert!(d.with_reservation("Test", limit, || Ok(())).is_err());
            d.finish()?;
        }
        _ => unreachable!(),
    }
    println!("completed");
    Ok(())
}
fn wait_for(path: impl AsRef<std::path::Path>) {
    for _ in 0..500 {
        if path.as_ref().exists() {
            return;
        }
        std::thread::sleep(Duration::from_millis(10));
    }
    panic!("missing {}", path.as_ref().display())
}

#[test]
fn services() {
    for case in [
        "deferred",
        "lazy",
        "chat",
        "missing-log",
        "defaults",
        "notify",
        "menu",
        "warning",
        "release",
        "disconnect",
    ] {
        let f = Fixture::new(case);
        let mut child = f.command(case);
        if case == "menu" || case == "disconnect" {
            child.env("BBSDEV_DRP", f.0.join("BBSDEV.DRP"));
        }
        success(&mut child);
    }
}

#[test]
fn competing_nodes() {
    let f = Fixture::new("locks");
    std::thread::scope(|s| {
        let mut cmd = f.command("holder");
        let holder = s.spawn(move || success(&mut cmd));
        wait_for(f.0.join("ready"));
        success(&mut f.command("contender"));
        holder.join().unwrap();
    });
}

#[test]
fn standalone_file_locks() -> Result<()> {
    use opendoors::{FileLock, LockMode};
    let fixture = Fixture::new("file-lock");
    let path = fixture.0.join("game.lock");
    let poll = Some(Duration::ZERO);
    use opendoors::LockStrategy;
    let missing = fixture.0.join("absent/Ω.lock");
    assert!(matches!(
        FileLock::try_acquire(
            &missing,
            LockMode::Shared,
            opendoors::LockStrategy::Portable
        ),
        Err(Error::FileLock { .. })
    ));
    let held = FileLock::try_acquire(&path, LockMode::Exclusive, LockStrategy::Native)?.unwrap();
    assert!(FileLock::try_acquire(&path, LockMode::Shared, LockStrategy::Native)?.is_none());
    held.release()?;
    assert!(
        matches!(FileLock::acquire(&missing,LockMode::Shared,poll,LockStrategy::Native),
      Err(opendoors::Error::FileLock { operation:"open",path,source }) if path==missing && source.kind()==std::io::ErrorKind::NotFound)
    );
    FileLock::acquire(
        fixture.0.join("Ω.lock"),
        LockMode::Shared,
        poll,
        LockStrategy::Native,
    )?
    .release()?;
    let first = FileLock::acquire(
        &path,
        LockMode::Shared,
        poll,
        opendoors::LockStrategy::Portable,
    )?;
    let second = FileLock::acquire(
        &path,
        LockMode::Shared,
        poll,
        opendoors::LockStrategy::Portable,
    )?;
    first.release()?;
    assert!(matches!(
        FileLock::acquire(
            &path,
            LockMode::Exclusive,
            poll,
            opendoors::LockStrategy::Portable
        ),
        Err(Error::Timeout)
    ));
    drop(second);
    FileLock::acquire(
        &path,
        LockMode::Exclusive,
        poll,
        opendoors::LockStrategy::Portable,
    )?
    .release()
}
