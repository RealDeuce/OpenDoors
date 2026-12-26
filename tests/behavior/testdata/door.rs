use opendoors::{Color, Connection, Door, Error, LaunchOverrides, Result, TimeRemaining};
use std::time::Duration;

fn main() -> Result<()> {
    let scenario = std::env::var("CASE").unwrap();
    let mut overrides = LaunchOverrides::default();
    if scenario == "lost" {
        overrides.security = Some(18);
    }
    let parsed = Door::builder().parse_args();
    if scenario == "reject" {
        if matches!(parsed, Err(Error::InvalidParameter(_))) {
            std::process::exit(2);
        }
        return Ok(());
    }
    let mut builder = parsed?.overrides(overrides);
    if scenario == "registry" {
        builder = builder.registry("nodes.syn");
    }
    if scenario == "native" {
        assert_eq!(
            opendoors::DoorBuilder::split_command_line(b"-MAXTIME \"two words\"")?,
            [b"".as_slice(), b"-MAXTIME", b"\"two", b"words\""]
        );
        builder = builder.native_args(["-MAXTIME", "6"]);
    }
    if scenario == "config" {
        builder = builder.config_file(opendoors::ConfigFile::Required("door.cfg".into()));
    }
    if scenario == "stdio" {
        builder = builder.port(0);
    }
    let mut d = builder.init()?;
    assert!(d.exit_info().is_none() && d.launch_settings()?.silent);
    assert_eq!(
        d.communications()?.uses_socket,
        scenario != "notify" && scenario != "stdio" && scenario != "handle"
    );
    for silent in [false, true] {
        d.set_silent(silent)?;
        assert_eq!(d.launch_settings()?.silent, silent);
    }
    let (u, s, t) = (d.user()?, d.system()?, d.terminal()?);
    let TimeRemaining::Finite(left) = d.time_remaining()? else {
        panic!("no time cap")
    };
    eprintln!(
        "@open {}|{}|{}|{}|{}|{}|{}|{}{}{}|{}",
        u.name,
        u.location,
        s.name,
        u.security,
        s.node,
        t.columns,
        t.rows,
        t.ansi as u8,
        t.avatar as u8,
        t.rip as u8,
        left.as_secs() / 60
    );
    if scenario == "registry" {
        assert!(matches!(
            d.with_reservation("Players", Duration::ZERO, || Ok(())),
            Err(Error::Timeout)
        ));
    }
    if scenario == "lines" {
        let end = d.elapsed()?;
        assert!(d.read_event_until(end)?.is_none());
    }
    if scenario == "identity" {
        eprintln!(
            "@identity {}|{}|{}",
            std::str::from_utf8(u.id.as_ref().unwrap().as_bytes()).unwrap(),
            std::str::from_utf8(u.name_bytes()).unwrap(),
            u.alias
        );
        let mut keys = d.operator_keys()?;
        keys.more_time = opendoors::OperatorKey::DISABLED;
        keys.less_time = opendoors::OperatorKey::DISABLED;
        d.set_operator_keys(keys)?;
        assert_eq!(d.operator_keys()?, keys);
    }
    if scenario == "bbsdev" {
        eprintln!(
            "@key {}",
            std::str::from_utf8(u.id.as_ref().unwrap().as_bytes()).unwrap()
        );
        d.write_raw(
            "雪".as_bytes(),
            opendoors::Destination::Remote,
            Some(Duration::from_secs(1)),
        )
        .unwrap();
    }
    if scenario == "plain" {
        assert!(matches!(
            d.set_color(Color::Yellow, Color::Black),
            Err(Error::NoAnsi)
        ));
    }
    if scenario == "gap" {
        d.set_color(Color::Yellow, Color::Black)?;
    }
    if scenario == "legacy" {
        assert_eq!(
            d.launch_settings()?.drop_file.unwrap(),
            std::path::PathBuf::from(std::env::var_os("EXPECT_PATH").unwrap())
        );
        assert_eq!(d.connection()?, Connection::Connected);
        Door::notify_hangup();
        assert_eq!(d.connection()?, Connection::Connected);
        assert!(d.set_unsolicited_output(false)?);
        assert!(!d.set_unsolicited_output(false)?);
        d.reset_inactivity()?;
        d.sleep(Duration::from_millis(1))?;
    }
    if scenario == "stdio" {
        assert!(!d.local_display_is_tty()? && !d.autodetect()?.ansi);
    }
    if scenario == "telnet" {
        let info = d.telnet_binary()?.unwrap();
        assert!(info.mode == opendoors::TelnetBinary::Both && !info.reported);
        d.write_raw(
            b"\r\xff",
            opendoors::Destination::Remote,
            Some(Duration::from_secs(1)),
        )
        .unwrap();
    }
    if scenario == "events" {
        assert!(matches!(
            d.set_dtr(true),
            Err(Error::Native { code: 8, .. })
        ));
        for enabled in [false, true] {
            d.set_eight_bit(enabled)?;
            assert_eq!(d.terminal()?.eight_bit, enabled);
        }
        d.clear_input()?;
        assert!(!d.key_pending()?);
    }
    d.print("Renée `%> ")?;
    if scenario == "edit" {
        let field = d.edit_field(
            "??????",
            Some(b"old"),
            opendoors::FieldOptions {
                row: 2,
                blank: '*',
                password: true,
                allow_cancel: true,
                ..Default::default()
            },
        )?;
        assert_eq!(field.action, opendoors::EditAction::Cancelled);
        assert_eq!(field.bytes, b"old");
        let text = d.edit_multiline(
            b"",
            opendoors::MultilineOptions {
                capacity: 128,
                ..Default::default()
            },
        )?;
        assert_eq!(text.bytes, b"Yo");
    }
    if scenario == "events" {
        let wait = Duration::from_secs(1);
        let event = d.read_event_timeout(wait)?.unwrap();
        assert_eq!(event.source, opendoors::InputSource::Remote);
        assert_eq!(event.key, opendoors::Key::Char('🔑'));
        assert_eq!(d.read_key()?, opendoors::Key::Up);
        let mut b = [1];
        assert_eq!(d.read_raw(&mut b, Some(wait))?, 1);
        assert_eq!(b, [0]);
    }
    if scenario == "legacy" {
        assert!(!d.set_unsolicited_output(true)?);
    }
    if scenario == "notify" {
        assert_eq!(d.connection()?, Connection::Connected);
        eprintln!("@answer {}", d.answer("PQ")?);
        Door::notify_hangup();
    }
    if scenario == "idle" || scenario == "expired" {
        assert!(d.set_unsolicited_output(false)?);
        if scenario == "idle" {
            d.set_inactivity(opendoors::Inactivity::new(
                Duration::from_secs(1),
                Duration::ZERO,
            ))?;
            d.reset_inactivity()?;
        } else {
            d.set_time_remaining(Duration::ZERO)?;
        }
        assert!(matches!(d.read_key(), Err(Error::SessionEnded)));
    } else if scenario == "lost" || scenario == "notify" {
        loop {
            match d.poll() {
                Err(Error::SessionEnded) => break,
                other => other?,
            }
        }
        assert!(matches!(d.set_silent(false), Err(Error::SessionEnded)));
    } else {
        if scenario == "lines" {
            eprintln!(
                "@lines {}|{}|{}",
                d.read_line(3)?,
                d.read_line(3)?,
                d.read_line(3)?
            );
        }
        if scenario == "lf" {
            eprintln!("@lf {}", d.read_line(3)?);
        }
        eprintln!("@answer {}", d.answer("PQ")?);
        if scenario == "telnet" {
            let info = d.telnet_binary()?.unwrap();
            assert!(info.mode == opendoors::TelnetBinary::Receive && info.reported);
        }
        if scenario == "registry" {
            d.with_reservation("Players", Duration::ZERO, || Ok(()))?;
        }
        if scenario == "gap" {
            d.set_time_remaining(Duration::from_secs(15 * 60))?;
        }
    }
    d.finish()?;
    let x = opendoors::exit_info().unwrap();
    eprintln!(
        "@exit {}|{}|{}|{}|{}{}",
        x.reason as u8,
        x.errorlevel,
        x.hangup as u8,
        x.minutes_remaining,
        x.ansi as u8,
        x.rip as u8
    );
    Ok(())
}
