#[path = "support/socket.rs"]
mod socket;
mod support;

use opendoors::{Door, Encoding, Error, Result};
use std::io::{Read, Write};
use support::{success, Fixture};

#[test]
fn borrowed_socket() -> std::io::Result<()> {
    let socket = std::net::TcpListener::bind("127.0.0.1:0")?;
    #[cfg(unix)]
    let raw = std::os::fd::AsRawFd::as_raw_fd(&socket) as usize;
    #[cfg(windows)]
    let raw = std::os::windows::io::AsRawSocket::as_raw_socket(&socket) as usize;
    assert!(opendoors::DoorBuilder::is_stream_socket(raw));
    assert!(!opendoors::DoorBuilder::is_stream_socket(usize::MAX));
    socket.local_addr()?;
    Ok(())
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    #[cfg(unix)]
    if case == "stdio" {
        let mut builder = Door::builder().silent().args(["--local"])?;
        builder = match std::env::var("TEST_ENCODING").as_deref() {
            Ok("cp437") => builder.encoding(Encoding::Cp437),
            Ok("utf8") => builder.encoding(Encoding::Utf8),
            _ => builder,
        };
        let mut door = builder.init()?;
        door.print("[é─]")?;
        let encoding = door.terminal()?.encoding;
        door.finish()?;
        println!("completed {encoding:?}");
        return Ok(());
    }
    let builder = Door::builder().silent().eight_bit(false);
    if case == "local" {
        let mut d = builder.port(255).connect_speed(14400).local().init()?;
        assert_eq!(d.line_settings()?.port, Some(255));
        assert_eq!(d.line_settings()?.connect_speed, 14400);
        assert!(!d.local_display_is_tty()?);
        let t = d.terminal()?;
        assert!(!t.eight_bit && !t.avatar);
        assert_eq!(t.rip_version, 0);
        d.set_eight_bit(true)?;
        d.set_ansi(false)?;
        d.set_avatar(true)?;
        d.set_rip(false)?;
        let detected = d.autodetect()?;
        assert!(detected.ansi && detected.avatar && detected.eight_bit && !detected.rip);
        assert!(matches!(d.set_dtr(true), Err(Error::Unsupported(_))));
        assert!(d.set_unsolicited_output(false)?);
        d.with_unsolicited_output_disabled(|d| {
            assert!(!d.set_unsolicited_output(true)?);
            Ok(())
        })?;
        assert!(!d.set_unsolicited_output(true)?);
        d.finish()?;
    } else {
        let mut peer = socket::pair(false, "UTF-8", false);
        let mut d = builder.port(0).baud(57600).init()?;
        let line = d.line_settings()?;
        assert_eq!(line.port, Some(0));
        assert_eq!(line.baud, 57600);
        assert!(line.carrier_detection);
        d.set_carrier_detection(false)?;
        assert!(!d.line_settings()?.carrier_detection);
        let t = d.terminal()?;
        assert!(t.eight_bit && !t.ansi);
        d.set_eight_bit(false)?;
        assert_eq!(d.terminal()?.encoding, Encoding::Utf8);
        assert!(!d.terminal()?.eight_bit);
        d.set_rip(false)?;
        let responder = std::thread::spawn(move || {
            for (query, reply) in [
                (b"\x1b[6n".as_slice(), b"\x1b[1;1R".as_slice()),
                (b"\x1b[!", b"rIp01234567890"),
            ] {
                let mut bytes = Vec::new();
                while !bytes.ends_with(query) {
                    let mut b = [0];
                    peer.read_exact(&mut b).unwrap();
                    bytes.push(b[0]);
                }
                peer.write_all(reply).unwrap();
            }
            peer
        });
        let detected = d.autodetect()?;
        let _peer = responder.join().unwrap();
        assert!(detected.ansi && detected.rip && !detected.avatar);
        assert!(matches!(d.set_dtr(true), Err(Error::Native { .. })));
        d.set_dtr(false)?;
        d.finish()?;
    }
    println!("completed");
    Ok(())
}

#[test]
fn terminal_and_connection() {
    for case in ["local", "probe"] {
        let f = Fixture::new(case);
        let mut child = f.command(case);
        if case == "probe" {
            child.env("BBSDEV_DRP", f.0.join("BBSDEV.DRP"));
        }
        success(&mut child);
    }
}

#[cfg(unix)]
#[test]
fn local_stdio_uses_character_locale_unless_overridden() {
    let f = Fixture::new("locale");
    for (all, ctype, lang, requested, expected) in [
        ("C.UTF-8", "C", "C", "", Encoding::Utf8),
        ("C", "en_US.UTF-8", "en_US.UTF-8", "", Encoding::Cp437),
        ("", "UTF-8", "C", "", Encoding::Utf8),
        ("", "C", "C.UTF-8", "", Encoding::Cp437),
        ("", "", "en_US.utf8", "", Encoding::Utf8),
        ("", "", "", "", Encoding::Cp437),
        ("C.UTF-8", "", "", "cp437", Encoding::Cp437),
        ("C", "", "", "utf8", Encoding::Utf8),
    ] {
        let mut command = f.command("stdio");
        command
            .env_remove("OPENDOORS_LOCAL_DISPLAY")
            .env("BBSDEV_DRP", f.0.join("must-be-ignored.drp"))
            .env("LC_ALL", all)
            .env("LC_CTYPE", ctype)
            .env("LANG", lang)
            .env("TEST_ENCODING", requested);
        let output = support::run(&mut command);
        assert!(output.status.success(), "{command:?}: {output:?}");
        let bytes = expected.encode("[é─]").unwrap();
        assert!(
            output.stdout.windows(bytes.len()).any(|s| s == bytes),
            "{command:?}: expected {expected:?}, got {:?}",
            output.stdout
        );
        assert!(
            String::from_utf8_lossy(&output.stdout).contains(&format!("completed {expected:?}"))
        );
    }
}
