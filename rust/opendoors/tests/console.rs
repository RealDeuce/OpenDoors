mod support;

use opendoors::{
    Cell, Door, Error, OperatorKey, Personality, PersonalityEvent, Rect, Result, StatusLine,
};
use std::{cell::RefCell, rc::Rc};
use support::{success, Fixture};

#[test]
fn child() -> Result<()> {
    if std::env::var_os("RUST_DOOR_SCENARIO").is_none() {
        return Ok(());
    }
    let base = || Door::builder().local().silent();
    for (name, rows) in [("", 0..=22), ("STANDARD", 0..=22), ("XX", 1..=25)] {
        assert!(matches!(
            base().add_personality(name, rows, |_, _| Ok(())).init(),
            Err(Error::InvalidParameter(_))
        ));
    }
    let seen = Rc::new(RefCell::new(Vec::new()));
    let log = seen.clone();
    let hot = OperatorKey::new(0x93, 0);
    let builder = base()
        .multiple_personalities(true)
        .default_personality(Personality::Standard)
        .add_personality("Rust", 0..=22, move |event, console| {
            log.borrow_mut().push(event);
            if !opendoors::PersonalityContext::has_console_helpers() {
                assert!(matches!(console.status_text(), Err(Error::Unsupported(_))));
                return Ok(());
            }
            match event {
                PersonalityEvent::Initialize => {
                    assert!(console.read_cells(Rect::new(0, 0, 0, 0)).is_err());
                    console.add_key(hot)?;
                    assert!(console.add_key(hot).is_err());
                    assert_eq!(console.user_age()?, None);
                }
                PersonalityEvent::Display(line) => {
                    console.set_status_text("Café")?;
                    assert_eq!(console.status_text()?, "Café");
                    assert!(console.set_status_text(&"x".repeat(80)).is_err());
                    console.set_cursor(23, 0)?;
                    console.set_attribute(0x1f)?;
                    console.write_bytes(b"A\0")?;
                    console.print(format_args!("{}%", 42))?;
                    let r = Rect::new(0, 23, 4, 23);
                    let cells = console.read_cells(r)?;
                    assert_eq!(
                        cells[0],
                        Cell {
                            character: 'A',
                            attribute: 0x1f
                        }
                    );
                    assert_eq!(cells[4].character, '%');
                    assert_eq!(cells[1].character, '\0');
                    assert!(console.write_cells(r, &cells[1..]).is_err());
                    console.write_cells(Rect::new(75, 24, 79, 24), &cells)?;
                    assert_eq!(console.read_cells(Rect::new(75, 24, 79, 24))?, cells);
                    assert!(console.set_cursor(25, 0).is_err());
                    assert!(console.read_cells(Rect::new(0, 0, 80, 24)).is_err());
                    assert!(console.read_cells(Rect::new(1, 0, 0, 0)).is_err());
                    assert_ne!(line, StatusLine::Hidden);
                }
                PersonalityEvent::Deinitialize => assert!(console.remove_key(hot)?),
                _ => {}
            }
            Ok(())
        });
    #[cfg(unix)]
    {
        assert!(!opendoors::PersonalityContext::has_console_helpers());
        assert!(matches!(builder.init(), Err(Error::Unsupported(_))));
    }
    #[cfg(windows)]
    let mut door = builder.init()?;
    #[cfg(unix)]
    let mut door = base().init()?;
    let builtin = [
        Personality::Standard,
        Personality::RemoteAccess,
        Personality::Wildcat,
        Personality::PcBoard,
        Personality::OneRow,
    ];
    for p in builtin {
        let result = door.set_personality(p);
        if cfg!(windows) {
            result?
        } else {
            assert!(matches!(result, Err(Error::Unsupported(_))))
        }
    }
    let status = StatusLine::Alternate2;
    if cfg!(windows) {
        door.set_personality("rust")?;
        door.set_status_line(status)?;
        assert_eq!(door.status_line()?, status);
        door.request_status_redraw()?;
        assert!(door.status_redraw_pending()?);
        door.poll()?;
        assert!(!door.status_redraw_pending()?);
        if opendoors::PersonalityContext::has_console_helpers() {
            assert!(door.hotkeys()?.contains(&hot));
            door.force_status_update()?;
            assert!(seen.borrow().contains(&PersonalityEvent::Update(status)));
        } else {
            assert!(matches!(
                door.force_status_update(),
                Err(Error::Unsupported(_))
            ));
        }
        door.set_status_line(StatusLine::Hidden)?;
        door.set_personality(Personality::Standard)?;
        assert!(!door.hotkeys()?.contains(&hot));
        door.check_callbacks()?;
        let list = seen.borrow();
        assert!(list.contains(&PersonalityEvent::Display(status)));
        assert!(list.contains(&PersonalityEvent::Deinitialize));
    } else {
        assert!(matches!(
            door.set_status_line(status),
            Err(Error::Unsupported(_))
        ));
        assert!(matches!(
            door.request_status_redraw(),
            Err(Error::Unsupported(_))
        ));
        assert!(matches!(
            door.force_status_update(),
            Err(Error::Unsupported(_))
        ));
    }
    door.finish()?;
    println!("completed");
    Ok(())
}

#[test]
fn classic_console() {
    success(&mut Fixture::new("console").command("console"))
}
