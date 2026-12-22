mod support;
use opendoors::{ColorMarkup, ColorWord, Door, Error, ListingColors, Result};
use std::fs;
use support::{success, Fixture};

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().local().silent();
    if case == "colors" {
        for name in ["bad\0", "123456789012345678901234567890123"] {
            assert!(matches!(
                Door::builder().color_name(ColorWord::Red, name).init(),
                Err(Error::InvalidParameter(_))
            ));
        }
        let mut d = builder.color_name(ColorWord::Red, "rouge").init()?;
        assert_eq!(d.color_name(ColorWord::Red)?, "ROUGE");
        assert_eq!(d.color_name(ColorWord::Blue)?, "BLUE");
        assert_eq!(d.parse_color("bright Rouge on Blue flashing")?, 0x9c);
        assert_eq!(d.parse_color("unknown")?, 7);
        assert!(d.parse_color("bad\0").is_err());
        assert_eq!(d.color_markup()?, ColorMarkup::default());
        d.clear_screen()?;
        d.print_colored(format_args!("`rouge`{}%n", 7))?;
        assert_eq!(d.attribute()?, Some(4));
        assert_eq!(d.cell(0, 0)?.attribute, 4);
        assert_eq!(d.cell(0, 2)?.character, 'n');
        let markup = ColorMarkup {
            delimiter: Some('~'),
            attribute_prefix: Some('\x01'),
        };
        d.set_color_markup(markup)?;
        assert_eq!(d.color_markup()?, markup);
        d.write_colored(b"~BRIGHT GREEN~a\x01\x9cZ")?;
        assert_eq!(d.cell(0, 3)?.attribute, 10);
        assert_eq!(d.cell(0, 4)?.attribute, 0x9c);
        d.set_color_markup(ColorMarkup::DISABLED)?;
        d.print_colored("`a`")?;
        assert_eq!(d.cell(0, 5)?.character, '`');
        assert!(d.write_colored(b"a\0b").is_err());
        assert!(d
            .set_color_markup(ColorMarkup {
                delimiter: Some('\0'),
                ..markup
            })
            .is_err());
        assert_eq!(d.color_markup()?, ColorMarkup::DISABLED);
        d.finish()?;
    } else {
        let mut d = builder.init()?;
        let mut display = d.file_display()?;
        display.page_pausing = false;
        display.allow_pause = false;
        display.allow_stop = false;
        display.remote_access_codes = true;
        display.simulate_modem = true;
        display.colors = ListingColors {
            title: 14,
            name: 11,
            size: 7,
            offline: 12,
            comment: 9,
        };
        d.set_file_display(display)?;
        assert_eq!(d.file_display()?, display);
        fs::write("screens.ans", b"@#ONE\r\nOnly\r\n@#TWO\r\nNext\r\n")?;
        d.clear_screen()?;
        d.send_file_section("screens", "ON")?;
        assert_eq!(d.cell(0, 0)?.character, 'O');
        assert_ne!(d.cell(1, 0)?.character, 'N');
        assert!(matches!(
            d.send_file_section("screens", "none"),
            Err(Error::SectionNotFound)
        ));
        assert!(d.send_file_section("screens", "a\0").is_err());
        assert!(d.send_file_section("screens", &"a".repeat(254)).is_err());
        fs::write("FILES.BBS", b" TITLE\r\nMISSING.ZIP  Test\r\n")?;
        d.clear_screen()?;
        d.list_files("")?;
        assert_eq!(d.cell(0, 1)?.attribute, 14);
        assert_eq!(d.cell(1, 0)?.character, 'M');
        assert_eq!(d.cell(1, 0)?.attribute, 11);
        fs::create_dir("files")?;
        fs::write("files/FILES.BBS", " Nested\n")?;
        d.list_files("files")?;
        d.list_files("files/FILES.BBS")?;
        assert!(d.list_files("missing/list.idx").is_err());
        assert!(d.list_files("x".repeat(100)).is_err());
        d.finish()?;
    }
    println!("completed");
    Ok(())
}

#[test]
fn colors_and_files() {
    for case in ["colors", "files"] {
        success(&mut Fixture::new(case).command(case));
    }
}
