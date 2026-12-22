//! Screen behavior through the safe API, each session in its own process.
#[path = "support/socket.rs"]
mod socket;
mod support;
use opendoors::{Cell, Door, EncodingErrors, Error, Rect, Result, ScrollMode, WindowStyle};
use std::io::Read;
use support::{success, Fixture};

const AREA: Rect = Rect::new(4, 2, 5, 3);

fn block() -> [Cell; 4] {
    [
        Cell {
            character: 'é',
            attribute: 0x1e,
        },
        Cell {
            character: '─',
            attribute: 0x4f,
        },
        Cell {
            character: 'X',
            attribute: 0x07,
        },
        Cell {
            character: 'Y',
            attribute: 0x2d,
        },
    ]
}

fn regions(door: &mut Door) -> Result<()> {
    let cells = block();
    door.set_cursor(1, 3)?;
    door.set_attribute(0x35)?;
    door.write_cells(AREA, &cells)?;
    assert_eq!(door.cell(2, 5)?, cells[1]);
    assert_eq!(door.cell(3, 4)?, cells[2]);
    assert_eq!(door.read_cells(AREA)?, cells);
    assert_eq!(door.cursor()?, (1, 3));
    door.print("P")?;
    assert_eq!(door.cell(1, 3)?.attribute, 0x35);
    assert!(door.write_cells(AREA, &cells[..3]).is_err());
    assert!(door.write_cells(Rect::new(0, 0, 0, 0), &cells).is_err());
    for bad in [
        Rect::new(2, 0, 1, 1),
        Rect::new(0, 1, 1, 0),
        Rect::new(0, 0, u16::MAX, u16::MAX),
        Rect::new(79, 24, 80, 25),
    ] {
        assert!(matches!(
            door.read_cells(bad),
            Err(Error::InvalidParameter(_))
        ));
        assert!(matches!(
            door.write_cells(bad, &cells),
            Err(Error::InvalidParameter(_))
        ));
    }
    let mut invalid = cells;
    invalid[0].character = 'Q';
    invalid[3].character = '☃';
    assert!(matches!(
        door.write_cells(AREA, &invalid),
        Err(Error::Encoding)
    ));
    assert_eq!(door.read_cells(AREA)?, cells);
    door.scroll_with(AREA, -1, ScrollMode::Overwrite)?;
    // The ANSI backend skips blanking. AVATAR is allowed to blank the first row.
    assert_eq!(
        door.read_cells(AREA)?,
        [cells[0], cells[1], cells[0], cells[1]]
    );
    door.scroll_with(AREA, 1, ScrollMode::Clear)?;
    assert_eq!(door.cell(3, 4)?.character, ' ');
    assert_eq!(door.cursor()?, (1, 4));
    Ok(())
}

fn windows(door: &mut Door) -> Result<()> {
    use std::panic::{catch_unwind, AssertUnwindSafe};
    let panel = Rect::new(1, 1, 11, 5);
    let style = WindowStyle {
        border: 0x1c,
        title: 0x1e,
        interior: 0x17,
    };
    door.write_cells(AREA, &block())?;
    let original = door.read_cells(panel)?;
    let result = door.with_window(panel, "é", style, |door| {
        assert_eq!(door.cell(1, 1)?.attribute, style.border);
        assert_eq!(
            door.cell(1, 6)?,
            Cell {
                character: 'é',
                attribute: style.title
            }
        );
        assert_eq!(
            door.cell(2, 4)?,
            Cell {
                character: ' ',
                attribute: style.interior
            }
        );
        let outer = door.read_cells(panel)?;
        let result = door.with_window(Rect::new(3, 2, 7, 4), "", style, |door| {
            assert_ne!(outer, door.read_cells(panel)?);
            Err::<(), _>(Error::Timeout)
        });
        assert!(matches!(result, Err(Error::Timeout)));
        assert_eq!(outer, door.read_cells(panel)?);
        Ok(42)
    })?;
    assert_eq!(result, 42);
    assert_eq!(door.read_cells(panel)?, original);
    assert!(catch_unwind(AssertUnwindSafe(|| {
        let _ = door.with_window::<()>(panel, "Test", style, |_| panic!("unwind"));
    }))
    .is_err());
    assert_eq!(door.read_cells(panel)?, original);
    for invalid in [
        Rect::new(0, 1, 1, 5),
        Rect::new(0, 0, 80, 4),
        Rect::new(3, 6, 5, 2),
    ] {
        assert!(matches!(
            door.with_window(invalid, "", style, |_| Ok(())),
            Err(Error::InvalidParameter(_))
        ));
    }
    assert!(matches!(
        door.with_window(panel, "bad\0title", style, |_| Ok(())),
        Err(Error::InvalidParameter(_))
    ));
    assert!(matches!(
        door.with_window(panel, "☃", style, |_| Ok(())),
        Err(Error::Encoding)
    ));
    Ok(())
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let mut builder = Door::builder().silent();
    let mut peer = if matches!(case.as_str(), "local" | "legacy" | "windows") {
        builder = builder.local();
        None
    } else if case == "avatar" {
        let peer = socket::pair(true, "IBM437", true);
        let mut record = std::fs::read_to_string("door32.sys")?
            .lines()
            .map(str::to_owned)
            .collect::<Vec<_>>();
        record[9] = "2".into();
        std::fs::write("door32.sys", record.join("\n") + "\n")?;
        builder = builder.drop_file("door32.sys");
        Some(peer)
    } else {
        Some(socket::pair(false, "UTF-8", case != "plain"))
    };
    if case == "replace" {
        builder = builder.encoding_errors(EncodingErrors::Replace);
    }
    builder.run(|door| {
        match case.as_str() {
            "local" | "remote" => regions(door)?,
            "windows" | "remote-windows" => windows(door)?,
            "plain" => {
                assert!(matches!(
                    door.with_window(
                        Rect::new(1, 1, 9, 6),
                        "",
                        WindowStyle::default(),
                        |_| Ok(())
                    ),
                    Err(Error::NoAnsi)
                ));
                assert!(matches!(door.read_cells(AREA), Err(Error::NoAnsi)));
                assert!(matches!(
                    door.write_cells(AREA, &block()),
                    Err(Error::NoAnsi)
                ));
            }
            "legacy" => {
                door.clear_screen()?;
                door.set_cursor(2, 3)?;
                door.set_attribute(0x1c)?;
                door.print("abc")?;
                let saved = door.save_local_screen()?;
                for _ in 0..2 {
                    door.clear_screen()?;
                    door.restore_local_screen(&saved)?;
                    assert_eq!(door.cursor()?, (2, 6));
                    assert_eq!(
                        door.cell(2, 4)?,
                        Cell {
                            character: 'b',
                            attribute: 0x1c
                        }
                    );
                }
            }
            "avatar" => {
                door.repeat('=', 5)?;
                let mut data = [0; 3];
                let socket = peer.as_mut().unwrap();
                socket.read_exact(&mut data)?;
                if data == [255, 253, 5] {
                    // Optional Telnet DO STATUS on DOOR32 startup.
                    socket.read_exact(&mut data)?;
                }
                assert_eq!(data, [25, b'=', 5]);
                assert_eq!(door.cell(0, 4)?.character, '=');
                door.write_cells(AREA, &block())?;
                door.scroll_with(AREA, -1, ScrollMode::Overwrite)?;
                assert_eq!(door.cell(2, 4)?.character, ' ');
                assert_eq!(door.cell(3, 4)?, block()[0]);
            }
            "repeat" => {
                door.repeat('x', 0)?;
                assert!(matches!(door.repeat('☃', 1), Err(Error::Encoding)));
                door.repeat('é', 3)?;
                let mut data = [0; 6];
                peer.as_mut().unwrap().read_exact(&mut data)?;
                assert_eq!(&data, "ééé".as_bytes());
                assert_eq!(door.cursor()?, (0, 3));
                assert_eq!(door.cell(0, 2)?.character, 'é');
            }
            "replace" => {
                door.repeat('☃', 2)?;
                assert_eq!(door.cell(0, 1)?.character, '?');
                let mut cells = block();
                cells[2].character = '☃';
                door.write_cells(AREA, &cells)?;
                assert_eq!(door.read_cells(AREA)?[2].character, '?');
            }
            _ => unreachable!(),
        }
        Ok(())
    })?;
    println!("completed");
    Ok(())
}

fn scenario(case: &str) {
    let f = Fixture::new(case);
    let mut command = f.command(case);
    command.env_remove("OPENDOORS_TELNET_BINARY");
    if !matches!(case, "local" | "legacy" | "avatar" | "windows") {
        command.env("BBSDEV_DRP", f.0.join("BBSDEV.DRP"));
    }
    success(&mut command);
}

#[test]
fn rectangular_cells_and_scrolling() {
    for case in ["local", "remote", "plain"] {
        scenario(case);
    }
}

#[test]
fn repeated_output_and_encoding() {
    for case in ["repeat", "replace", "avatar"] {
        scenario(case);
    }
}

#[test]
fn legacy_local_snapshot() {
    scenario("legacy");
}

#[test]
fn nested_windows_restore_in_reverse_order() {
    scenario("windows");
    scenario("remote-windows");
}
