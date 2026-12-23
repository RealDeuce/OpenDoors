#[path = "support/socket.rs"]
mod socket;
mod support;

use opendoors::{
    Door, EditAction, EditorInput, Error, FieldOptions, MenuAction, MultilineOptions, Rect, Result,
    TextFormat,
};
use std::{
    io::Write,
    panic::{catch_unwind, AssertUnwindSafe},
};
use support::{success, Fixture};

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let mut peer = socket::pair(false, "IBM437", case != "plain");
    let mut d = Door::builder().silent().init()?;
    match case.as_str() {
        "plain" => {
            assert!(d.read_line_bytes(0, 0..=255).is_err());
            assert!(d.read_line_bytes(usize::MAX, 0..=255).is_err());
            assert!(d
                .read_line_bytes(1, std::ops::RangeInclusive::new(9, 8))
                .is_err());
            peer.write_all(b"ab1x2\x0834\r\x82\x83\r\0Q\r")?;
            assert_eq!(d.read_line_bytes(2, b'0'..=b'9')?, b"13");
            assert_eq!(d.read_line_bytes(5, 128..=255)?, b"\x82\x83");
            assert_eq!(d.read_line_bytes(5, 0..=255)?, b"\0Q");
            assert!(matches!(
                d.edit_multiline(b"", MultilineOptions::default()),
                Err(Error::NoAnsi)
            ));
        }
        "field" => {
            let opts = FieldOptions {
                row: 1,
                column: 1,
                ..FieldOptions::default()
            };
            assert!(d.edit_field("", None, opts).is_err());
            assert!(d.edit_field(&"?".repeat(81), None, opts).is_err());
            assert!(d.edit_field("??", Some(b"x\0"), opts).is_err());
            assert!(d
                .edit_field("?", None, FieldOptions { column: 79, ..opts })
                .is_err());
            peer.write_all(b"x7x x-!1d1bx/|fxa1Q1jx+1r|w!3xn@\r")?;
            let field = d.edit_field("#%9*CADFHL'-'MTUWXY?", None, opts)?;
            assert_eq!(field.action, EditAction::Accepted);
            assert_eq!(field.bytes, b"7 -!db/Faq-J+Rw3N@");
            // DEL is translated to the Delete command before byte validation.
            peer.write_all(b"\xe0\xe4\x82\x90\xdb\xa4\xfe\x82\x7f\xff\r")?;
            let field = d.edit_field_with_input("MLX*U**", None, opts, EditorInput::Cp437)?;
            assert_eq!(field.bytes, b"\x90\x82\xa4\xfe\x90\xff");
            peer.write_all(b"\x01a\x82\xe0\r")?;
            let field = d.edit_field_with_input("U'-'#Y", None, opts, EditorInput::Unrestricted)?;
            assert_eq!(field.bytes, b"a-\x82\xe0");
            peer.write_all(b"\r")?;
            let field =
                d.edit_field_with_input("MM", Some(b"\x82\x90"), opts, EditorInput::Cp437)?;
            assert_eq!(field.bytes, b"\x90\x82");
            d.set_encoding(opendoors::Encoding::Utf8)?;
            peer.write_all("αé\rßα\u{1a}éé\u{1a}é".as_bytes())?;
            let field = d.edit_field_with_input("U", None, opts, EditorInput::Cp437)?;
            assert_eq!(field.bytes, b"\x90");
            let mut calls = 0;
            let text = d.edit_multiline_with_input(
                b"",
                MultilineOptions::default(),
                EditorInput::Cp437,
                |door, _| {
                    calls += 1;
                    if calls == 1 {
                        assert_eq!(door.read_key_byte()?, 0xc3);
                        assert_eq!(door.read_key_byte()?, 0xa9);
                        return Ok(MenuAction::Resume);
                    }
                    Ok(MenuAction::Exit)
                },
            )?;
            assert!(text.bytes.starts_with(b"\xe1\xe0\x82"));
            assert_eq!(d.read_key_byte()?, 0xc3);
            assert_eq!(d.read_key_byte()?, 0xa9);
            d.set_encoding(opendoors::Encoding::Cp437)?;
            let fields = FieldOptions {
                field_mode: true,
                ..opts
            };
            peer.write_all(b"\x1b[A\t")?;
            assert_eq!(
                d.edit_field("?", Some(b"A"), fields)?.action,
                EditAction::Previous
            );
            assert_eq!(
                d.edit_field("?", Some(b"A"), fields)?.action,
                EditAction::Next
            );
            peer.write_all(b"\rx12")?;
            let fill = FieldOptions {
                require_full: true,
                auto_enter: true,
                ..opts
            };
            assert_eq!(d.edit_field("##", None, fill)?.bytes, b"12");
            peer.write_all(b"\r")?;
            let literal = FieldOptions {
                fixed_literals: true,
                leave_blank: true,
                ..opts
            };
            assert!(d.edit_field("'-'?", None, literal)?.bytes.is_empty());
            peer.write_all(b"\x1b[H\x1b[2~\x1b[3~x\x08\r")?;
            let strict = FieldOptions {
                strict: true,
                no_redraw: true,
                ..opts
            };
            assert_eq!(d.edit_field("??", Some(b"ab"), strict)?.bytes, b"xb");
            let masked = FieldOptions {
                password: true,
                blank: '*',
                keep_blank: true,
                show_size: true,
                auto_delete: true,
                allow_cancel: true,
                ..opts
            };
            peer.write_all(b"x\x1b")?;
            let field = d.edit_field("??????", Some(b"secret"), masked)?;
            assert_eq!(field.action, EditAction::Cancelled);
            assert_eq!(field.bytes, b"secret");
            assert_eq!(d.cell(1, 1)?.character, '*');
        }
        "multi" => {
            let opts = MultilineOptions {
                area: Some(Rect::new(1, 1, 29, 6)),
                capacity: 79,
                format: TextFormat::NoWordWrap,
                grow: false,
            };
            assert!(d.edit_multiline(b"bad\0data", opts).is_err());
            assert!(d
                .edit_multiline(
                    b"",
                    MultilineOptions {
                        capacity: usize::MAX,
                        ..opts
                    }
                )
                .is_err());
            assert!(d
                .edit_multiline(
                    b"",
                    MultilineOptions {
                        area: Some(Rect::new(0, 0, 0, 0)),
                        ..opts
                    }
                )
                .is_err());
            peer.write_all(b"AB\tC\x1a\x1a")?;
            let mut calls = 0;
            let text = d.edit_multiline_with(b"", opts, |door, bytes| {
                assert!(bytes.starts_with(b"AB") && bytes.contains(&b'C'));
                door.print("menu")?;
                assert!(matches!(
                    door.edit_multiline(b"", opts),
                    Err(Error::Unsupported(_))
                ));
                calls += 1;
                Ok(if calls == 1 {
                    MenuAction::Resume
                } else {
                    MenuAction::Exit
                })
            })?;
            assert_eq!(calls, 2);
            assert_eq!(text.capacity, 79);
            assert!(text.bytes.starts_with(b"AB"));
            peer.write_all(b"\x82\xe0\xdb\xff\x1a")?;
            let high = d.edit_multiline_with_input(b"", opts, EditorInput::Cp437, |_, _| {
                Ok(MenuAction::Exit)
            })?;
            assert!(high.bytes.starts_with(b"\x82\xe0\xdb\xff"));
            let grow = MultilineOptions {
                capacity: 3,
                grow: true,
                format: TextFormat::Lines,
                ..opts
            };
            peer.write_all(b"Growing text\x1a")?;
            let text = d.edit_multiline(b"", grow)?;
            assert!(text.capacity > 3);
            assert!(text.bytes.starts_with(b"Growing text"));
            peer.write_all(b"\x1a")?;
            let error = d.edit_multiline_with(b"abc", grow, |_, _| Err(Error::Encoding));
            assert!(matches!(error, Err(Error::Encoding)));
            peer.write_all(b"\x1a")?;
            assert!(catch_unwind(AssertUnwindSafe(|| {
                d.edit_multiline_with(b"", opts, |_, _| panic!("editor callback"))
            }))
            .is_err());
            for format in [TextFormat::Paragraphs, TextFormat::Ftsc] {
                peer.write_all(b"AB\rC\x1a")?;
                let result = d.edit_multiline(
                    b"",
                    MultilineOptions {
                        format,
                        ..Default::default()
                    },
                )?;
                assert!(result.bytes.starts_with(if format == TextFormat::Ftsc {
                    b"AB\rC"
                } else {
                    b"AB\nC"
                }));
            }
        }
        _ => unreachable!(),
    }
    d.finish()?;
    println!("completed");
    Ok(())
}

#[test]
fn byte_and_screen_editors() {
    for case in ["plain", "field", "multi"] {
        let f = Fixture::new(case);
        success(f.command(case).env("BBSDEV_DRP", f.0.join("BBSDEV.DRP")));
    }
}
