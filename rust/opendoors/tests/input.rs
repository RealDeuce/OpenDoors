#[path = "support/socket.rs"]
mod socket;
mod support;
use opendoors::{Connection, Door, EncodingErrors, Error, InputSource, Key, Result};
use std::{
    io::Write,
    time::{Duration, Instant},
};
use support::{success, Fixture};

// A successful socket write can precede delivery into the native queue.
fn await_queue(d: &mut Door) -> Result<()> {
    let start = Instant::now();
    while !d.key_pending()? {
        assert!(start.elapsed() < Duration::from_secs(1), "no input queued");
        std::thread::sleep(Duration::from_millis(1));
    }
    Ok(())
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent();
    if matches!(case.as_str(), "telnet_fin" | "raw_fin") {
        let telnet = case == "telnet_fin";
        let mut peer = socket::pair(telnet, "IBM437", true);
        let mut d = builder
            .drop_file(if telnet { "door32.sys" } else { "BBSDEV.DRP" })
            .init()?;
        peer.write_all(b"xq")?;
        peer.shutdown(std::net::Shutdown::Write)?;
        await_queue(&mut d)?;
        d.poll()?;
        assert_eq!(d.read_key()?, Key::Char('x'));
        d.poll()?;
        assert_eq!(d.read_key()?, Key::Char('q'));
        assert!(matches!(
            d.read_event_timeout(Duration::from_secs(2)),
            Err(Error::SessionEnded)
        ));
        assert_eq!(
            opendoors::exit_info().unwrap().reason,
            opendoors::ExitReason::CarrierLost
        );
        println!("completed");
        return Ok(());
    }
    #[cfg(unix)]
    if case == "stdio_replay" {
        let mut d = builder
            .local()
            .eof_policy(opendoors::EofPolicy::Disconnect)
            .encoding(opendoors::Encoding::Utf8)
            .encoding_errors(EncodingErrors::Replace)
            .init()?;
        assert_eq!(d.read_key()?, Key::Char('�'));
        d.poll()?;
        assert_eq!(d.read_key()?, Key::Char('q'));
        assert!(matches!(d.poll(), Err(Error::SessionEnded)));
        println!("completed");
        return Ok(());
    }
    #[cfg(unix)]
    if case == "stdio_hangup" {
        let mut d = builder.local().host_managed_sighup(true).init()?;
        assert_eq!(d.connection()?, Connection::Local);
        std::thread::spawn(Door::notify_hangup).join().unwrap();
        assert!(matches!(d.poll(), Err(Error::SessionEnded)));
        println!("completed");
        return Ok(());
    }
    if case == "local" || case == "stdio" {
        let mut d = builder.local().init()?;
        assert_eq!(d.connection()?, Connection::Local);
        if case == "stdio" {
            let key = d.read_event()?;
            assert_eq!(key.source, InputSource::Local);
            assert_eq!(key.key, Key::Char('q'));
            d.print("local echo")?;
            assert!(d
                .write_raw(b"wire", opendoors::Destination::Remote, None)
                .is_err());
        } else {
            assert_eq!(d.poll_event()?, None);
            assert_eq!(d.poll_input()?, None);
            d.sleep(Duration::ZERO)?;
            d.sleep(Duration::from_nanos(99))?;
            assert!(d.sleep(Duration::MAX).is_err());
            d.reset_inactivity()?;
        }
        d.finish()?;
        println!("completed");
        return Ok(());
    }
    let mut peer = socket::pair(false, if case == "keys" { "IBM437" } else { "UTF-8" }, true);
    let mut d = builder
        .encoding_errors(if case == "lossy" {
            EncodingErrors::Replace
        } else {
            EncodingErrors::Strict
        })
        .init()?;
    #[cfg(unix)]
    if case == "modes" {
        // Socket carrier is independent of standard I/O hangup notifications.
        Door::notify_hangup();
    }
    assert_eq!(d.connection()?, Connection::Connected);
    match case.as_str() {
        "modes" => {
            use opendoors::{ByteKey, InputMode, InputWait};
            let start = d.elapsed()?;
            d.sleep(Duration::from_millis(10))?;
            assert!(d.elapsed()? >= start);
            assert_eq!(d.poll_key_byte()?, None);
            assert!(d.answer_byte(b"").is_err());
            assert!(d.answer_byte(b"a\0").is_err());
            assert!(d.answer_byte(b"\n").is_err());
            peer.write_all(b"\x05\x05\0\xff\x1b[A\n\x82\r\nxy\x91")?;
            await_queue(&mut d)?;
            assert!(d.read_event_until(Duration::MAX).is_err());
            assert_eq!(d.read_event_until(Duration::ZERO)?, None);
            let until = d.elapsed()? + Duration::from_secs(1);
            let event = d
                .read_byte_event(InputMode::Normal, InputWait::Until(until))?
                .unwrap();
            assert_eq!(event.source, InputSource::Remote);
            assert_eq!(event.key, ByteKey::Extended(Key::Up));
            let event = d
                .read_byte_event(InputMode::RawControl, InputWait::Forever)?
                .unwrap();
            assert_eq!(event.key, ByteKey::Byte(5));
            for b in b"\0\xff\x1b[A" {
                let event = d
                    .read_byte_event(InputMode::Raw, InputWait::Timeout(Duration::from_secs(1)))?
                    .unwrap();
                assert_eq!(event.key, ByteKey::Byte(*b));
            }
            assert_eq!(d.read_key_byte()?, 0x82);
            assert_eq!(d.last_key_source()?, InputSource::Remote);
            assert_eq!(d.answer_byte(b"\r")?, b'\r');
            assert_eq!(d.answer_byte(b"\nYN")?, b'Y');
            assert_eq!(d.answer_byte(b"\x91")?, 0x91);
            assert_eq!(d.read_byte_event(InputMode::Normal, InputWait::Poll)?, None);
            peer.write_all(b"\xc3")?;
            let end = d.elapsed()? + Duration::from_millis(100);
            assert_eq!(d.read_event_until(end)?, None);
            assert!(d.elapsed()? >= end);
            assert!(d.poll_key_byte().is_err());
            assert!(d.autodetect().is_err());
            let lead = d.read_byte_event(InputMode::Raw, InputWait::Poll)?.unwrap();
            assert_eq!(lead.key, ByteKey::Byte(0xc3));
            peer.write_all(b"\xa9\xff")?;
            peer.write_all("🔑é\x05\x05é�é\nZ".as_bytes())?;
            for (mode, want) in [
                (InputMode::Cp437, ByteKey::Byte(0x82)),
                (InputMode::Cp437RawControl, ByteKey::Byte(5)),
                (InputMode::Cp437, ByteKey::Extended(Key::Up)),
                (InputMode::Normal, ByteKey::Byte(0xc3)),
                (InputMode::RawControl, ByteKey::Byte(0xa9)),
            ] {
                let e = d.read_byte_event(mode, InputWait::Until(until))?.unwrap();
                assert_eq!(e.source, InputSource::Remote);
                assert_eq!(e.key, want);
            }
            assert_eq!(d.read_key()?, Key::Char('�'));
            assert_eq!(d.read_event_until(until)?.unwrap().key, Key::Char('é'));
            await_queue(&mut d)?;
            assert_eq!(d.poll_key_byte()?, Some(b'Z'));
            peer.write_all(b"\xf0\x9f\x94")?;
            let mode = InputMode::Cp437;
            let short = InputWait::Timeout(Duration::from_millis(40));
            assert!(d.read_byte_event(mode, short)?.is_none());
            assert!(d
                .read_byte_event(InputMode::Raw, InputWait::Until(Duration::ZERO))?
                .is_none());
            assert_eq!(d.read_byte_timeout(Duration::ZERO)?, Some(0xf0));
            peer.write_all(b"\x91Z")?;
            assert_eq!(
                d.read_byte_event(mode, InputWait::Forever)?.unwrap().key,
                ByteKey::Byte(b'Z')
            );
            peer.write_all(b"\xf0\x9f")?;
            assert!(d.read_byte_event(mode, short)?.is_none());
            peer.write_all(b"\x94\x91")?;
            assert_eq!(d.read_key()?, Key::Char('🔑'));
        }
        "keys" => {
            peer.write_all(b"Z\x82\x1b[A\x1b[24~\x05\x00\x4b")?;
            await_queue(&mut d)?;
            let first = d.poll_event()?.unwrap();
            assert_eq!(first.source, InputSource::Remote);
            assert_eq!(first.key, Key::Char('Z'));
            for expected in [
                Key::Char('é'),
                Key::Up,
                Key::Function(12),
                Key::Char('\x05'),
                Key::Left,
            ] {
                assert_eq!(d.read_key()?, expected)
            }
            peer.write_all(b"D")?;
            await_queue(&mut d)?;
            d.clear_input()?;
            assert!(d.poll_event()?.is_none());
            peer.write_all(b"ab\x08cde\rxy")?;
            assert!(d.read_line(0).is_err());
            assert!(d.read_line(usize::MAX).is_err());
            assert_eq!(d.read_line(3)?, "acd");
            assert!(d.answer("").is_err());
            assert_eq!(d.answer("YN")?, 'Y');
            let o = opendoors::ReadOptions::default();
            peer.write_all(b"a\r\nb\r\nc\r\nd\r\nxq")?;
            assert_eq!(d.read_line(1)?, "a");
            assert_eq!(d.read_line_with(1, o)?.as_deref(), Some("b"));
            assert_eq!(d.read_cp437(1, o)?, Some(vec![b'c']));
            assert_eq!(d.read_line(1)?, "d");
            assert_eq!(d.read_char(o)?, Some('x'));
            assert_eq!(d.answer_with("PQ", None, o)?, Some('Q'));
            peer.write_all(b"0200\r\n\r\nx2")?;
            assert!(matches!(
                d.read_int(5..=20, None, None, {
                    let mut opts = o;
                    opts.invalid_attribute = Some(14);
                    opts
                }),
                Err(Error::InvalidInput)
            ));
            assert_eq!(d.read_int(0..=20, Some(0), None, o)?, Some(0));
            assert!(d
                .pause(
                    "\0",
                    opendoors::PauseOptions {
                        inline: true,
                        attribute: Some(4),
                        ..Default::default()
                    }
                )
                .is_err());
            let p = opendoors::ChoicePage::new(2, 2);
            assert!(d.select_page(&["short"], &p, o).is_err());
            assert_eq!(d.pause("?", Default::default())?, 'x');
            assert_eq!(d.select(&["a", "b"], 2, o)?, Some(1));
        }
        "lines" => {
            peer.write_all(b"first\r\nsecond\r\n\r\nlast\n")?;
            for expected in ["first", "second", "", "last"] {
                assert_eq!(d.read_line(20)?, expected);
            }
            peer.write_all(b"one\r")?;
            assert_eq!(d.read_line(20)?, "one");
            assert!(d.read_event_timeout(Duration::from_millis(10))?.is_none());
            peer.write_all(b"\nK\r\rZ\r\n\n")?;
            assert_eq!(d.read_key()?, Key::Char('K'));
            assert_eq!(d.read_line(20)?, "");
            assert_eq!(d.read_line(20)?, "");
            assert_eq!(d.read_line(20)?, "Z");
            assert_eq!(d.read_byte_timeout(Duration::from_secs(1))?, Some(b'\n'));
            assert_eq!(d.read_key()?, Key::Char('\n'));
            peer.write_all(b"\r")?;
            assert_eq!(d.read_line(20)?, "");
            d.clear_input()?;
            peer.write_all(b"\n")?;
            assert_eq!(d.read_key()?, Key::Char('\n'));
        }
        "time" => {
            assert!(d.read_event_timeout(Duration::MAX).is_err());
            for delay in [
                Duration::ZERO,
                Duration::from_nanos(99),
                Duration::from_millis(20),
            ] {
                let start = Instant::now();
                assert!(d.read_event_timeout(delay)?.is_none());
                assert!(start.elapsed() < Duration::from_millis(200));
            }
            peer.write_all(b"\x1b")?;
            await_queue(&mut d)?;
            let start = Instant::now();
            assert_eq!(
                d.read_event_timeout(Duration::from_millis(20))?
                    .unwrap()
                    .key,
                Key::Char('\x1b')
            );
            assert!(start.elapsed() < Duration::from_millis(200));
            peer.write_all(b"M")?;
            assert_eq!(
                d.read_event_timeout(Duration::from_millis(u32::MAX as u64 - 1))?
                    .unwrap()
                    .key,
                Key::Char('M')
            );
        }
        "utf8" | "lossy" => {
            for b in [0xf0, 0x9f, 0x94] {
                peer.write_all(&[b])?;
                assert!(d.read_event_timeout(Duration::from_millis(15))?.is_none());
            }
            peer.write_all(b"\x91\xc3X\xffA")?;
            assert_eq!(d.read_key()?, Key::Char('🔑'));
            for next in ['X', 'A'] {
                if case == "lossy" {
                    assert_eq!(d.read_key()?, Key::Char('�'))
                } else {
                    assert!(matches!(d.read_key(), Err(Error::Encoding)))
                }
                assert_eq!(d.read_key()?, Key::Char(next));
            }
            peer.write_all(b"\xc3")?;
            assert!(d.read_event_timeout(Duration::from_millis(20))?.is_none());
            d.clear_input()?;
            peer.write_all("AéZ\r".as_bytes())?;
            assert_eq!(d.read_line(3)?, "Aé");
        }
        "lost" | "manual_lost" => {
            let manual = case == "manual_lost";
            if manual {
                d.set_carrier_detection(false)?;
            }
            let closer = std::thread::spawn(move || {
                std::thread::sleep(Duration::from_millis(30));
                drop(peer);
            });
            let result = d.read_event_timeout(Duration::from_secs(1));
            closer.join().unwrap();
            if manual {
                assert!(matches!(result, Err(Error::Disconnected)), "{result:?}");
                assert!(d.exit_info().is_none());
            } else {
                assert!(matches!(result, Err(Error::SessionEnded)), "{result:?}");
                assert_eq!(
                    d.exit_info().unwrap().reason,
                    opendoors::ExitReason::CarrierLost
                );
            }
        }
        _ => unreachable!(),
    }
    d.finish()?;
    println!("completed");
    Ok(())
}

#[test]
fn socket_half_close() {
    for case in ["telnet_fin", "raw_fin"] {
        let f = Fixture::new(case);
        success(&mut f.command(case));
    }
}

#[test]
fn timed_and_blocking() {
    for case in [
        "local",
        "modes",
        "keys",
        "time",
        "utf8",
        "lossy",
        "lost",
        "manual_lost",
        "lines",
    ] {
        let f = Fixture::new(case);
        let mut child = f.command(case);
        if case != "local" {
            child.env("BBSDEV_DRP", f.0.join("BBSDEV.DRP"));
        }
        success(&mut child);
    }
}

#[cfg(unix)]
#[test]
fn local_stdio() {
    let f = Fixture::new("stdio");
    let file = f.0.join("keys");
    std::fs::write(&file, b"q").unwrap();
    success(
        f.command("stdio_hangup")
            .env_remove("OPENDOORS_LOCAL_DISPLAY")
            .stdin(std::process::Stdio::from(
                std::fs::File::open(&file).unwrap(),
            )),
    );
    let result = support::run(
        f.command("stdio")
            .env_remove("OPENDOORS_LOCAL_DISPLAY")
            .stdin(std::process::Stdio::from(
                std::fs::File::open(file).unwrap(),
            )),
    );
    let text = String::from_utf8_lossy(&result.stdout);
    assert!(
        result.status.success() && text.contains("completed") && text.contains("local echo"),
        "{result:?}"
    );
}

#[cfg(unix)]
#[test]
fn replay_before_disconnect() {
    let f = Fixture::new("replay");
    let path = f.0.join("input");
    std::fs::write(&path, [0xc3, b'q']).unwrap();
    success(
        f.command("stdio_replay")
            .env_remove("OPENDOORS_LOCAL_DISPLAY")
            .stdin(std::fs::File::open(path).unwrap()),
    );
}
