#[path = "support/socket.rs"]
mod socket;
mod support;
use opendoors::{DisplayStyle, Door, Error, PopupMenu, PopupResult, Result};
use std::{
    io::Write,
    panic::{catch_unwind, AssertUnwindSafe},
};
use support::{success, Fixture};

#[test]
fn menus() {
    let f = Fixture::new("popups");
    success(&mut f.command("menus"));
}

#[test]
fn child() -> Result<()> {
    if std::env::var_os("RUST_DOOR_SCENARIO").is_none() {
        return Ok(());
    }
    let mut peer = socket::pair(true, "IBM437", true);
    let mut style = DisplayStyle {
        menu_title: 0x2e,
        menu_border: 0x3f,
        chat_caller: 0x1a,
        ..DisplayStyle::default()
    };
    let mut door = Door::builder()
        .silent()
        .drop_file("door32.sys")
        .display_style(style)
        .init()?;
    assert_eq!(door.display_style()?.menu_title, 0x2e);
    style.border.upper_left = b'+';
    style.menu_hotkey = 0x1f;
    style.menu_selected_hotkey = 0x3e;
    style.chat_operator = 0x2d;
    style.page_prompt = 0x19;
    style.local_window = 0x50;
    door.set_display_style(style)?;
    assert_eq!(door.display_style()?, style);
    let mut menu = PopupMenu::new(2, 4, &["^Open", "E^xit"]);
    menu.title = Some("File");
    menu.allow_cancel = true;
    menu.pulldown = true;
    let original = door.cell(2, 4)?;
    for invalid in [
        PopupMenu::new(0, 0, &[]),
        PopupMenu::new(24, 79, &["X"]),
        PopupMenu::new(2, 3, &["a|b"]),
        PopupMenu::new(1, 0, &["Hello^"]),
    ] {
        assert!(matches!(
            door.popup_menu(invalid),
            Err(Error::InvalidParameter(_))
        ));
    }
    door.set_ansi(false)?;
    assert!(matches!(door.popup_menu(menu), Err(Error::NoAnsi)));
    door.set_ansi(true)?;
    peer.write_all(b"x")?;
    assert_eq!(door.popup_menu(menu)?, PopupResult::Selected(1));
    assert_eq!(door.cell(2, 4)?, original);
    for (key, expected) in [
        (b'4', PopupResult::Left),
        (b'6', PopupResult::Right),
        (27, PopupResult::Cancelled),
    ] {
        peer.write_all(&[key])?;
        assert_eq!(door.popup_menu(menu)?, expected);
    }
    peer.write_all(b"x")?;
    door.with_popup(menu, |popup| {
        assert_eq!(popup.choose()?, PopupResult::Selected(1));
        let corner = popup.door().cell(2, 4)?;
        assert_eq!((corner.character, corner.attribute), ('+', 0x3f));
        peer.write_all(b"y")?;
        assert_eq!(
            popup
                .door()
                .popup_menu(PopupMenu::new(2, 4, &["Yes", "No"]))?,
            PopupResult::Selected(0)
        );
        assert_eq!(popup.door().cell(2, 4)?, corner);
        peer.write_all(b"\r")?;
        assert_eq!(popup.choose()?, PopupResult::Selected(1));
        Ok(())
    })?;
    assert_eq!(door.cell(2, 4)?, original);
    peer.write_all(b"o")?;
    assert!(catch_unwind(AssertUnwindSafe(|| {
        let _ = door.with_popup(menu, |popup| -> Result<()> {
            assert_eq!(popup.choose()?, PopupResult::Selected(0));
            panic!("intentional unwind");
        });
    }))
    .is_err());
    assert_eq!(door.cell(2, 4)?, original);
    peer.write_all(b"o")?;
    assert!(matches!(
        door.with_popup(menu, |popup| -> Result<()> {
            popup.choose()?;
            Err(Error::Unsupported("application"))
        }),
        Err(Error::Unsupported("application"))
    ));
    assert_eq!(door.cell(2, 4)?, original);
    door.finish()?;
    println!("completed menus");
    Ok(())
}
