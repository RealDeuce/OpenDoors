mod support;
use opendoors::{ConfigFile, ConfigKeyword, CustomLine, Door, DropFileFormat, Error, Result};
use std::{cell::RefCell, fs, path::PathBuf, rc::Rc};

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent();
    match case.as_str() {
        "defaults" | "disabled" => {
            let mut builder = builder.local();
            if case == "defaults" {
                builder = builder.config_file(ConfigFile::Default);
            } else {
                fs::write("door.cfg", "SystemName Ignored\n")?;
            }
            let mut door = builder.init()?;
            assert_eq!(
                door.config_file()?,
                (case == "defaults").then(|| PathBuf::from("door.cfg"))
            );
            assert_ne!(door.system()?.name, "Ignored");
            assert_eq!(ConfigKeyword::ALL.len(), 49);
            for key in ConfigKeyword::ALL {
                assert_eq!(door.config_keyword(key)?, key.default_name());
            }
            assert_eq!(CustomLine::ALL.len(), 25);
            for line in CustomLine::ALL {
                assert_eq!(door.custom_line(line)?, line.default_name());
            }
            door.finish()?;
        }
        "custom" => {
            assert!(matches!(
                Door::builder()
                    .config_keyword(ConfigKeyword::Node, "x".repeat(33))
                    .init(),
                Err(Error::InvalidParameter(_))
            ));
            assert!(matches!(
                Door::builder().custom_line(CustomLine::Rip, "a\0").init(),
                Err(Error::InvalidParameter(_))
            ));
            fs::write("players.dat", "Grace Hopper\n51\nYes\n20\n")?;
            fs::write("launch.cfg","; ignored\n BbsTitle  Test BBS ; comment\nCustomFileName players.dat\nCustomFileLine caller\nCustomFileLine Security\nCustomFileLine LocalMode\nCustomFileLine MinutesLeft\n Extra hello world   \nflag\n")?;
            let seen = Rc::new(RefCell::new(Vec::new()));
            let copy = seen.clone();
            let mut door = builder
                .config_file(ConfigFile::Required("launch.cfg".into()))
                .config_keyword(ConfigKeyword::SystemName, "BbsTitle")
                .custom_line(CustomLine::UserName, "caller")
                .on_config_line(move |keyword, options| {
                    copy.borrow_mut()
                        .push((keyword.to_owned(), options.to_owned()))
                })
                .init()?;
            assert_eq!(door.config_file()?, Some("launch.cfg".into()));
            assert_eq!(door.config_keyword(ConfigKeyword::SystemName)?, "BBSTITLE");
            assert_eq!(door.custom_line(CustomLine::UserName)?, "CALLER");
            assert_eq!(door.drop_file_info()?.format, DropFileFormat::Custom);
            assert_eq!(door.user()?.name, "Grace Hopper");
            assert_eq!(door.user()?.security, 51);
            assert_eq!(door.system()?.name, "Test BBS");
            let lines = seen.borrow();
            assert_eq!(lines.len(), 8);
            assert_eq!(lines[0], ("BBSTITLE".into(), "Test BBS".into()));
            assert_eq!(lines[6], ("EXTRA".into(), "hello world".into()));
            assert_eq!(lines[7], ("FLAG".into(), String::new()));
            door.finish()?;
        }
        "panic" => {
            fs::write("door.cfg", "Extra value\n")?;
            assert!(matches!(
                builder
                    .local()
                    .config_file(ConfigFile::Default)
                    .on_config_line(|_, _| panic!("callback"))
                    .init(),
                Err(Error::CallbackPanicked)
            ));
        }
        _ => unreachable!(),
    }
    println!("completed");
    Ok(())
}

#[test]
fn native_configuration() {
    for case in ["defaults", "disabled", "custom", "panic"] {
        let fixture = support::Fixture::new(case);
        support::success(&mut fixture.command(case));
    }
}
