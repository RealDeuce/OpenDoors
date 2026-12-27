#[path = "support/socket.rs"]
mod socket;
mod support;
use opendoors::{Color, Destination::*, Door, EncodingErrors, Error, Rect, Result};
use std::{fs, io::Read, time::Duration};
use support::{success, Fixture};

fn screen(d: &mut Door) -> Result<()> {
    let mut frame = opendoors::Canvas::new(3, 1)?;
    let glyph = opendoors::Glyph {
        character: '丁',
        width: 2,
        attribute: 7,
        foreground: 7,
        background: 0,
    };
    assert!(frame.put(2, 0, glyph).is_err());
    frame.put(1, 0, glyph)?;
    frame.invalidate(Remote)?;
    assert!(d
        .canvas_capabilities(&mut frame, Both, Default::default())
        .is_err());
    assert!(d
        .present(&mut frame, Both, Default::default(), (0, 0))
        .is_err());
    assert!(d
        .present(&mut frame, Both, Default::default(), (1, 2))
        .is_err());
    d.clear_screen()?;
    d.set_color(Color::Yellow, Color::Blue)?;
    d.print(format_args!("{}% `red`", 42))?;
    assert_eq!(d.cursor()?, (0, 9));
    assert_eq!(d.cell(0, 2)?.character, '%');
    assert_eq!(d.cell(0, 3)?.attribute, 0x1e);
    assert!(d.supports_color()? && d.supports_cursor()?);
    let mut p = opendoors::Pager {
        rows: 1,
        lines: 1,
        ..Default::default()
    };
    assert_eq!(d.page_chunk(&mut p, b"held")?, 0);
    d.finish_page(&mut p)?;
    d.print_literal("%", 4)?;
    d.print("!")?;
    assert_eq!(d.cell(0, 9)?.attribute, 4);
    assert_eq!(d.cell(0, 10)?.attribute, 0x1e);
    assert!(matches!(
        d.print_batch(&[("bad", 4), ("☃", 1)]),
        Err(Error::Encoding)
    ));
    d.print_batch(&[("A", 4), ("B", 2)])?;
    assert_eq!(d.cell(0, 11)?.attribute, 4);
    assert_eq!(d.cell(0, 12)?.attribute, 2);
    assert_eq!(d.attribute()?, Some(0x1e));
    d.set_attribute(7)?;
    assert!(!d.try_set_cursor(300, 0)?);
    assert!(d.try_set_cursor(1, 0)?);
    d.println("é┌─┐")?;
    assert_eq!(d.cursor()?, (2, 0));
    assert_eq!(d.cell(1, 0)?.character, 'é');
    assert_eq!(d.cell(1, 2)?.character, '─');
    assert!(matches!(d.print("prefix☃"), Err(Error::Encoding)));
    assert!(d.set_cursor(u16::MAX, 0).is_err());
    assert!(d.cell(0, u16::MAX).is_err());
    assert!(d.draw_box(Rect::new(2, 2, 1, 2)).is_err());
    assert!(d.draw_box(Rect::new(2, 2, 256, 3)).is_err());
    assert!(d.scroll(Rect::new(0, 3, 2, 1), 1).is_err());
    assert!(d.write_encoded(b"no", Local).is_err());
    assert!(d.write_emulated(b"no", Remote).is_err());
    assert!(d.write_emulated(b"no\0", Both).is_err());
    assert_eq!(d.cursor()?, (2, 0));
    d.write_emulated(b"\x1b[3;1Hxyz", Both)?;
    assert_eq!(d.cell(2, 0)?.character, 'x');
    d.set_cursor(2, 1)?;
    d.clear_line()?;
    assert_eq!(d.cell(2, 1)?.character, ' ');
    d.scroll(Rect::new(0, 0, 4, 2), 1)?;
    assert_eq!(d.cell(0, 0)?.character, 'é');
    d.draw_box(Rect::new(1, 4, 9, 9))?;
    assert_ne!(d.cell(4, 1)?.character, ' ');
    Ok(())
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent();
    if case == "local" {
        builder.local().run(|d| {
            screen(d)?;
            assert!(matches!(
                d.write_encoded(b"remote only", Remote),
                Err(Error::Unsupported(_))
            ));
            assert_eq!(
                d.write_raw(b"xyz", Remote, None).unwrap_err().unsent,
                b"xyz"
            );
            Ok(())
        })?;
    } else {
        let telnet = case == "telnet";
        let mut peer = socket::pair(
            telnet,
            if case == "utf8" { "UTF-8" } else { "IBM437" },
            case != "plain",
        );
        let mut d = if telnet {
            builder.drop_file("door32.sys")
        } else {
            builder.encoding_errors(if case == "screen" {
                EncodingErrors::Strict
            } else {
                EncodingErrors::Replace
            })
        }
        .init()?;
        let expected = match case.as_str() {
            "screen" => {
                screen(&mut d)?;
                d.set_cursor(24, 79)?;
                assert_eq!(d.cursor()?, (24, 79));
                let saved = d.save_screen()?;
                d.clear_screen()?;
                assert_eq!(d.cell(0, 0)?.character, ' ');
                // SAFETY: The exclusive owner is idle. Model a changed caller
                // dimension and restore it before another native operation.
                let ptr = unsafe { opendoors_sys::od_control_get() };
                // SAFETY: Only this child accesses the control field.
                unsafe {
                    (*ptr).user_screenwidth = 79;
                }
                assert!(d.restore_screen(&saved).is_err());
                // SAFETY: Restore the original width under the same ownership.
                unsafe {
                    (*ptr).user_screenwidth = 80;
                }
                d.restore_screen(&saved)?;
                assert_eq!(d.cell(0, 0)?.character, 'é');
                assert_eq!(d.cursor()?, (24, 79));
                d.finish()?;
                println!("completed");
                return Ok(());
            }
            "short" => {
                let data: Vec<_> = (0..16 * 1024 * 1024).map(|i| (i % 251) as u8).collect();
                let first = d
                    .write_raw(&data, Remote, Some(Duration::ZERO))
                    .unwrap_err();
                assert!(matches!(first.error, Error::Timeout));
                assert!(first.accepted > 0);
                assert_eq!(first.unsent, &data[first.accepted..]);
                let mut received = vec![0; data.len()];
                let reader = std::thread::spawn(move || {
                    peer.read_exact(&mut received).unwrap();
                    (peer, received)
                });
                d.write_raw(first.unsent, Remote, Some(Duration::from_secs(5)))
                    .map_err(|e| e.error)?;
                let (_peer, received) = reader.join().unwrap();
                assert!(received == data, "retry changed the byte stream");
                d.finish()?;
                println!("completed");
                return Ok(());
            }
            "plain" | "file" => {
                if case == "plain" {
                    assert!(!d.terminal()?.ansi);
                    assert!(matches!(d.set_attribute(4), Err(Error::NoAnsi)));
                    assert!(matches!(
                        d.draw_box(Rect::new(0, 0, 2, 2)),
                        Err(Error::NoAnsi)
                    ));
                }
                fs::write("greet.ans", "graphics")?;
                fs::write("greet.asc", "plain")?;
                assert!(d.send_file("missing").is_err());
                assert!(d.send_file("greet\0").is_err());
                d.send_file("greet")?;
                if case == "plain" {
                    b"plain".to_vec()
                } else {
                    b"graphics".to_vec()
                }
            }
            "telnet" => {
                d.write_raw(b"\xff\0\rZ\r\n", Remote, None)
                    .map_err(|e| e.error)?;
                b"\xff\xff\0\r\0Z\r\n".to_vec()
            }
            _ => {
                d.write_emulated(b"private", Local)?;
                assert!(d.write_encoded(b"no", Local).is_err());
                assert!(d.write_emulated(b"no\0", Both).is_err());
                for dest in [Both, Local] {
                    let err = d.write_raw(b"no", dest, None).unwrap_err();
                    assert_eq!(err.accepted, 0);
                }
                assert!(d
                    .write_raw(b"no", Remote, Some(Duration::from_millis(u32::MAX.into())))
                    .is_err());
                d.println("%`red`é─☃")?;
                assert_eq!(d.cell(0, 6)?.character, 'é');
                assert_eq!(d.cell(0, 7)?.character, '─');
                d.write_encoded(b"R\0T", Remote)?;
                d.write_raw(b"\x82\0", Remote, Some(Duration::from_nanos(1)))
                    .map_err(|e| e.error)?;
                assert_eq!(d.cursor()?, (1, 0));
                let mut text = if case == "utf8" {
                    "%`red`é─?\r\n".as_bytes().to_vec()
                } else {
                    b"%`red`\x82\xc4?\r\n".to_vec()
                };
                text.extend_from_slice(b"R\0T\x82\0");
                text
            }
        };
        let mut actual = vec![0; expected.len()];
        peer.read_exact(&mut actual)?;
        // Some 6.3 builds request RFC 859 STATUS when opening DOOR32.
        // Consume exactly that negotiation, then check the full NVT payload.
        const DO_STATUS: &[u8] = &[255, 253, 5];
        if telnet && actual.starts_with(DO_STATUS) {
            let payload = actual.len() - DO_STATUS.len();
            actual.copy_within(DO_STATUS.len().., 0);
            peer.read_exact(&mut actual[payload..])?;
        }
        assert_eq!(actual, expected);
        d.finish()?;
    }
    println!("completed");
    Ok(())
}

#[test]
fn display_and_transport() {
    for case in [
        "local", "screen", "cp437", "utf8", "telnet", "file", "plain", "short",
    ] {
        let f = Fixture::new(case);
        let mut child = f.command(case);
        child.env_remove("OPENDOORS_TELNET_BINARY");
        if case != "telnet" && case != "local" {
            child.env("BBSDEV_DRP", f.0.join("BBSDEV.DRP"));
        }
        success(&mut child);
    }
}
