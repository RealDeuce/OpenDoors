mod support;
use opendoors::{Door, Encoding, Error, Result, TimeRemaining};
use std::{fs, time::Duration};
use support::{success, Fixture};

const MINUTE: Duration = Duration::from_secs(60);

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent().node(5);
    if case == "cleanup" || case == "both" {
        // A directory cannot be opened for rewriting as a text record.
        let result = builder.drop_file("door.sys").run(|_| {
            fs::remove_file("door.sys")?;
            fs::create_dir("door.sys")?;
            if case == "both" {
                Err(Error::Unsupported("fixture"))
            } else {
                Ok(())
            }
        });
        let failure = result.unwrap_err();
        let failure = if case == "both" {
            let Error::Cleanup {
                application,
                cleanup,
            } = failure
            else {
                panic!("lost cleanup error: {failure}")
            };
            assert!(matches!(*application, Error::Unsupported("fixture")));
            *cleanup
        } else {
            failure
        };
        assert!(
            matches!(failure,Error::Native{operation:"shutdown",code} if code==opendoors_sys::ERR_FILEOPEN as i32)
        );
        println!("completed {case}");
        return Ok(());
    }
    let mut door = match case.as_str() {
        "door32" => builder.drop_file("door32.sys"),
        "gap" => builder.drop_file("door.sys").max_time(45 * MINUTE),
        "local" => builder.args(["--node", "8", "--local"])?,
        "bbsdev" => builder,
        "deadline" => builder.max_time(2 * MINUTE),
        _ => panic!("unexpected scenario"),
    }
    .init()?;
    let user = door.user()?;
    let system = door.system()?;
    let terminal = door.terminal()?;
    let remaining = door.time_remaining()?;
    match case.as_str() {
        "door32" => {
            assert_eq!(user.name, "Fixture Caller");
            assert_eq!(user.id.as_ref().unwrap().as_bytes(), b"17:Fixture Caller");
            assert_eq!(user.alias, "Fixture Alias");
            assert_eq!(user.security, 42);
            assert_eq!(system.node, 3);
            assert_eq!(remaining, TimeRemaining::Finite(MINUTE * 60));
            door.set_time_remaining(MINUTE * 11)?;
        }
        "gap" => {
            assert_eq!(user.location, "Café");
            assert_eq!(user.security, 42);
            assert_eq!(terminal.rows, 30);
            assert_eq!(remaining, TimeRemaining::Finite(MINUTE * 45));
            door.set_time_remaining(MINUTE * 40)?;
        }
        "local" => {
            assert_eq!(system.node, 8);
            assert_eq!(terminal.columns, 80);
            assert_eq!(terminal.rows, 23);
            // SAFETY: The only owner is idle. Exercise an empty native identity
            // and expired time without deallocating or replacing native storage.
            unsafe {
                let ptr = opendoors_sys::od_control_get();
                (*ptr).user_name[0] = 0;
                (*ptr).user_handle[0] = 0;
                (*ptr).user_timelimit = -1;
            }
            assert!(door.user()?.id.is_none());
            assert_eq!(
                door.time_remaining()?,
                TimeRemaining::Finite(Duration::ZERO)
            );
            assert!(!user.name.is_empty());
        }
        "deadline" => {
            assert_eq!(remaining, TimeRemaining::Finite(2 * MINUTE));
            door.set_time_remaining(2 * MINUTE)?;
        }
        "bbsdev" => {
            assert_eq!(user.name, "Renée");
            assert_eq!(user.name_bytes(), "Renée".as_bytes());
            assert_eq!(user.alias, user.name);
            assert_eq!(user.security, 65535);
            assert_eq!(user.id.as_ref().unwrap().as_bytes(), "🔑:42".as_bytes());
            assert_eq!(system.name, "The Café");
            assert_eq!(system.sysop, "Jörg");
            assert_eq!(system.node, 7);
            assert_eq!((terminal.columns, terminal.rows), (100, 33));
            assert_eq!(terminal.encoding, Encoding::Cp437);
            assert_eq!(remaining, TimeRemaining::AtMaximum);
            door.set_time_remaining(MINUTE * 5)?;
        }
        _ => unreachable!(),
    }
    assert!(terminal.ansi);
    door.finish()?;
    assert!(user.id.is_some());
    println!("completed {case}");
    Ok(())
}

#[test]
fn disposable_records() {
    let f = Fixture::new("records");
    success(
        f.command("local")
            .env("BBSDEV_DRP", "ignored-relative-path"),
    );
    let path = f.0.join("door32.sys");
    let text = "0\n0\n0\nBBS\n17\nFixture Caller\nFixture Alias\n42\n60\n1\n3\n";
    fs::write(&path, text).unwrap();
    success(&mut f.command("door32"));
    assert_eq!(fs::read_to_string(&path).unwrap(), text);
    fs::remove_file(&path).unwrap();
    let path = f.0.join("door.sys");
    let mut gap = ["0"; 31];
    for (i, s) in [
        (0, "COM0:STDIO"),
        (2, "8N1"),
        (3, "3"),
        (4, "N"),
        (9, "Fixture Caller"),
        (10, "Café"),
        (11, "555-1212"),
        (12, "555-1213"),
        (13, "unused"),
        (14, "42"),
        (18, "60"),
        (19, "GR"),
        (20, "30"),
        (23, "plain protocol"),
        (24, "01-02-24"),
        (25, "17"),
    ] {
        gap[i] = s;
    }
    let bytes = format!("{}\n", gap.join("\n"))
        .chars()
        .map(|ch| if ch == 'é' { 0x82 } else { ch as u8 })
        .collect::<Vec<_>>();
    fs::write(&path, bytes).unwrap();
    success(&mut f.command("gap"));
    let bytes = fs::read(&path).unwrap();
    let rewritten = String::from_utf8_lossy(&bytes);
    assert_eq!(rewritten.lines().nth(18), Some("55"));
    for case in ["cleanup", "both"] {
        fs::write(&path, &bytes).unwrap();
        success(&mut f.command(case));
        fs::remove_dir(&path).unwrap();
    }
    let path = f.0.join("BBSDEV.DRP");
    let text="1.0\nlocal\n\nRenée\n🔑:42\n100\n33\nY\nN\n1.332\n\nIBM437\nen-US\nBBS 1.0\nThe Café\nJörg\n65535\n7\nN\n";
    fs::write(&path, text).unwrap();
    success(f.command("bbsdev").env("BBSDEV_DRP", &path));
    assert_eq!(fs::read_to_string(&path).unwrap(), text);
    let deadline = text.replace("1.332\n\n", "1.332\n2099-01-01T00:00:00Z\n");
    fs::write(&path, &deadline).unwrap();
    success(f.command("deadline").env("BBSDEV_DRP", &path));
    assert_eq!(fs::read_to_string(&path).unwrap(), deadline);
    fs::write(&path, "malformed\n").unwrap();
    let out = support::run(f.command("bbsdev").env("BBSDEV_DRP", &path));
    assert_eq!(out.status.code(), Some(1));
    assert!(String::from_utf8_lossy(&out.stderr).contains("BBSDEV.DRP"));
}
