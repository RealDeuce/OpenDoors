#[path = "support/socket.rs"]
mod socket;
mod support;

use opendoors::{
    Destination::Remote, Door, Error, Inactivity, Key, Notification, Result, TelnetBinary,
};
use std::{
    io::{Read, Write},
    panic::{catch_unwind, AssertUnwindSafe},
    time::Duration,
};
use support::{success, Fixture};

const LIMIT: Duration = Duration::from_secs(2);

unsafe extern "C" fn exit_on_resume() {
    // SAFETY: Invoked synchronously by the kernel on the session thread.
    unsafe {
        (*opendoors_sys::od_control_get()).od_ker_exec = None;
        opendoors_sys::od_exit(0, 0);
    }
}

fn check_disabled() {
    // SAFETY: The session thread owns the native state. Setting the same
    // value again lets the test read back the previous value.
    assert_eq!(unsafe { opendoors_sys::od_enable_unsolicited_output(0) }, 0);
}

fn check_enabled() {
    // SAFETY: Called on the owning thread between application operations.
    assert_ne!(unsafe { opendoors_sys::od_enable_unsolicited_output(1) }, 0);
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent();
    match case.as_str() {
        "ended" | "ended-owned" => {
            let mut door = builder.local().init()?;
            if case == "ended" {
                let result = door.with_unsolicited_output_disabled(|d| {
                    // SAFETY: Trigger shutdown during work, before restoration.
                    unsafe {
                        (*opendoors_sys::od_control_get()).od_ker_exec = Some(exit_on_resume)
                    };
                    d.poll()
                });
                assert!(matches!(result, Err(Error::SessionEnded)), "{result:?}");
                door.finish()?;
            } else {
                let mut scope = door.suppress_unsolicited_output().map_err(|(_, e)| e)?;
                // SAFETY: The sole owner installs a static kernel callback.
                unsafe { (*opendoors_sys::od_control_get()).od_ker_exec = Some(exit_on_resume) };
                assert!(matches!(scope.door().poll(), Err(Error::SessionEnded)));
                let (door, restored) = scope.restore();
                restored?;
                door.finish()?;
            }
        }
        "owned" => {
            let door = builder.local().init()?;
            check_enabled();
            let mut scope = door.suppress_unsolicited_output().map_err(|(_, e)| e)?;
            check_disabled();
            scope
                .door()
                .with_unsolicited_output_disabled(|d| d.poll())?;
            check_disabled();
            let (door, restored) = scope.restore();
            restored?;
            check_enabled();
            let scope = door.suppress_unsolicited_output().map_err(|(_, e)| e)?;
            // SAFETY: Static callback installed by the sole session owner.
            unsafe {
                (*opendoors_sys::od_control_get()).od_ker_exec = Some(exit_on_resume);
            }
            let (door, restored) = scope.restore();
            assert!(matches!(restored, Err(Error::SessionEnded)));
            door.finish()?;
        }
        "scope" => {
            let mut door = builder.local().init()?;
            assert_eq!(door.telnet_binary()?, None);
            assert!(matches!(
                door.read_byte_timeout(Duration::ZERO),
                Err(Error::Unsupported(_))
            ));
            check_enabled();
            door.with_unsolicited_output_disabled(|d| {
                check_disabled();
                assert!(matches!(
                    d.with_unsolicited_output_disabled::<()>(|_| Err(Error::Encoding)),
                    Err(Error::Encoding)
                ));
                check_disabled();
                d.reset_inactivity()
            })?;
            check_enabled();
            assert!(catch_unwind(AssertUnwindSafe(|| {
                let _: Result<()> = door.with_unsolicited_output_disabled(|_| panic!("unwind"));
            }))
            .is_err());
            check_enabled();
            let result: Result<()> = door.with_unsolicited_output_disabled(|_| {
                // SAFETY: Register a static, non-panicking callback while idle.
                unsafe {
                    (*opendoors_sys::od_control_get()).od_ker_exec = Some(exit_on_resume);
                }
                Err(Error::Timeout)
            });
            assert!(matches!(result, Err(Error::Cleanup{application,cleanup})
                if matches!(*application, Error::Timeout) && matches!(*cleanup, Error::SessionEnded)));
            door.finish()?;
        }
        "warning" => {
            let span = Duration::from_secs(5);
            let mut door = builder
                .local()
                .notifications()
                .inactivity(Inactivity::new(span, span))
                .init()?;
            door.with_unsolicited_output_disabled(|d| {
                d.reset_inactivity()?;
                d.sleep(Duration::from_millis(1200))?;
                assert!(d.drain_notifications().is_empty());
                Ok(())
            })?;
            assert!(matches!(
                &door.drain_notifications()[..],
                [Notification::TimeMessage(_)]
            ));
            door.finish()?;
        }
        "inherited" => {
            let mut peer = socket::pair(true, "IBM437", true);
            let record = std::fs::read_to_string("door32.sys")?;
            let id = record.lines().nth(1).unwrap();
            std::fs::write(
                "door32.sys",
                record.replacen(&format!("\n{id}\n"), "\n0\n", 1),
            )?;
            let mut overrides = opendoors::LaunchOverrides::default();
            overrides.security = Some(18);
            let mut d = builder
                .overrides(overrides)
                .args([
                    "--node",
                    "0",
                    "--socket",
                    id,
                    "--drop",
                    "door32.sys",
                    "--security",
                    "0",
                    "--username",
                    "Grace",
                ])?
                .init()?;
            assert_eq!(d.system()?.node, 1);
            assert_eq!(d.user()?.name, "Grace");
            assert_eq!(d.user()?.security, 18);
            assert_eq!(d.telnet_binary()?, None);
            d.write_raw(b"\xffZ", Remote, Some(LIMIT)).unwrap();
            let mut reply = [0; 2];
            peer.read_exact(&mut reply)?;
            assert_eq!(reply, [255, b'Z']);
            d.finish()?;
        }
        "raw" => {
            let mut peer = socket::pair(false, "UTF-8", true);
            let mut d = builder.init()?;
            assert_eq!(d.telnet_binary()?, None);
            assert_eq!(d.read_raw(&mut [], None)?, 0);
            assert_eq!(d.read_byte_timeout(Duration::ZERO)?, None);
            assert!(d.read_byte_timeout(Duration::MAX).is_err());
            assert!(matches!(
                d.read_raw(&mut [0], Some(Duration::from_millis(5))),
                Err(Error::Timeout)
            ));
            let data = b"\0\x1b[A\xff\xc3\x82\r\n\x13";
            peer.write_all(data)?;
            let mut bytes = [0; 10];
            let mut n = 0;
            while n < bytes.len() {
                n += d.read_raw(&mut bytes[n..], Some(LIMIT))?;
            }
            assert_eq!(&bytes, data);
            peer.write_all(b"\xc3")?;
            assert!(d.read_event_timeout(Duration::from_millis(50))?.is_none());
            peer.write_all(b"\xa9\0")?;
            assert_eq!(d.read_byte_timeout(LIMIT)?, Some(0xc3));
            assert_eq!(d.read_byte_timeout(LIMIT)?, Some(0xa9));
            assert_eq!(d.read_byte_timeout(LIMIT)?, Some(0));
            // A failed decode leaves the non-continuation byte for replay.
            // Raw mode must never skip it to consume a later byte.
            peer.write_all(b"\xc3XY")?;
            assert!(matches!(d.read_event_timeout(LIMIT), Err(Error::Encoding)));
            assert!(matches!(
                d.read_byte_timeout(LIMIT),
                Err(Error::Unsupported(_))
            ));
            assert_eq!(d.read_key()?, Key::Char('X'));
            assert_eq!(d.read_byte_timeout(LIMIT)?, Some(b'Y'));
            peer.write_all(b"\xc3")?;
            assert!(d.read_event_timeout(Duration::from_millis(50))?.is_none());
            d.clear_input()?;
            peer.write_all(b"Z")?;
            assert_eq!(d.read_byte_timeout(LIMIT)?, Some(b'Z'));
            d.finish()?;
        }
        mode => {
            let (configured, rx, tx) = match mode {
                "none" => (TelnetBinary::None, false, false),
                "rx" => (TelnetBinary::Receive, true, false),
                "tx" => (TelnetBinary::Transmit, false, true),
                "both" => (TelnetBinary::Both, true, true),
                _ => unreachable!(),
            };
            let mut peer = socket::pair(true, "IBM437", true);
            let mut d = builder
                .drop_file("door32.sys")
                .telnet_binary_fallback(TelnetBinary::None)
                .native_args(["-telnetbinary", "none"])
                .args(["--telnet-binary", mode])?
                .init()?;
            let info = d.telnet_binary()?.unwrap();
            assert_eq!(info.mode, configured);
            assert!(!info.reported);
            let mut request = [0; 3];
            peer.read_exact(&mut request)?;
            assert_eq!(request, [255, 253, 5]);
            d.write_raw(b"\r\xff", Remote, Some(LIMIT))
                .map_err(|e| e.error)?;
            let expected: &[u8] = if tx { b"\r\xff\xff" } else { b"\r\0\xff\xff" };
            let mut wire = vec![0; expected.len()];
            peer.read_exact(&mut wire)?;
            assert_eq!(wire, expected);
            // An immediate attempt cannot fit this expanded stream into
            // the native 4096-byte frame. Resume in original byte units.
            let payload = [0xff; 4096];
            let short = d
                .write_raw(&payload, Remote, Some(Duration::ZERO))
                .unwrap_err();
            assert!(matches!(short.error, Error::Timeout));
            assert!(short.accepted > 0 && short.accepted < payload.len());
            assert_eq!(short.unsent, &payload[short.accepted..]);
            d.write_raw(short.unsent, Remote, Some(LIMIT))
                .map_err(|e| e.error)?;
            let mut escaped = [0; 8192];
            peer.read_exact(&mut escaped)?;
            assert!(escaped.iter().all(|&byte| byte == 255));
            peer.write_all(b"\r\0\xff\xff")?;
            assert_eq!(d.read_byte_timeout(LIMIT)?, Some(13));
            if rx {
                assert_eq!(d.read_byte_timeout(LIMIT)?, Some(0));
            }
            assert_eq!(d.read_byte_timeout(LIMIT)?, Some(255));
            peer.write_all(&[255, 251, 5])?;
            assert_eq!(d.read_byte_timeout(Duration::from_millis(50))?, None);
            let mut query = [0; 9];
            peer.read_exact(&mut query)?;
            assert_eq!(query, [255, 250, 5, 1, 255, 240, 255, 254, 5]);
            // A valid report overrides the fallback even after WONT STATUS.
            peer.write_all(&[255, 250, 5, 0, 251, 0, 255, 240, 255, 252, 5, 13, 0])?;
            assert_eq!(d.read_byte_timeout(LIMIT)?, Some(13));
            assert_eq!(d.read_byte_timeout(LIMIT)?, Some(0));
            let info = d.telnet_binary()?.unwrap();
            assert_eq!(info.mode, TelnetBinary::Receive);
            assert!(info.reported);
            d.write_raw(b"\r", Remote, Some(LIMIT))
                .map_err(|e| e.error)?;
            let mut cr = [0; 2];
            peer.read_exact(&mut cr)?;
            assert_eq!(cr, [13, 0]);
            d.finish()?;
        }
    }
    println!("completed");
    Ok(())
}

#[test]
fn transport() {
    assert!(Door::builder().args(["--telnet-binary", "bad"]).is_err());
    assert!(Door::builder().args(["--telnet-binary"]).is_err());
    for case in [
        "ended",
        "ended-owned",
        "inherited",
        "raw",
        "owned",
        "scope",
        "warning",
        "none",
        "rx",
        "tx",
        "both",
    ] {
        let fixture = Fixture::new(case);
        let mut cmd = fixture.command(case);
        if case == "raw" {
            cmd.env("BBSDEV_DRP", fixture.0.join("BBSDEV.DRP"));
        }
        cmd.env("OPENDOORS_TELNET_BINARY", "BOTH");
        success(&mut cmd);
    }
}
