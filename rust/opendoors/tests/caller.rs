mod support;
use opendoors::{Door, DropFileFormat, Encoding, Error, Result, Secret, TimeRemaining};
use std::{fs, time::Duration};
use support::{success, Fixture};

const MINUTE: Duration = Duration::from_secs(60);

// Windows can pass a CRT file handle opened during native inspection
// to a concurrently spawned test child. Keep these fixtures independent
// through teardown so each test can remove its own records immediately.
#[cfg(windows)]
static CALLER_FIXTURE: std::sync::Mutex<()> = std::sync::Mutex::new(());

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent().node(5);
    if case == "inspect" {
        let record = opendoors::DropRecord::detect("Door32.Sys", None)?;
        fs::remove_file(&record.path)?;
        let mut door = builder.drop_record(record).init()?;
        assert_eq!(door.user()?.name, "Renée");
        assert!(!door.user()?.display_name().is_empty());
        assert!(!door.terminal()?.fits(0, 1));
        let _ = door.physical_size()?;
        let _ = door.screen_generation()?;
        assert_eq!(door.geometry()?.page_length, 23);
        door.finish()?;
        println!("completed {case}");
        return Ok(());
    }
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
    if case == "ra2" || case == "qbbs" || case == "classic" {
        let path = std::path::PathBuf::from("b".repeat(130)).join("exitinfo.bbs");
        let mut door = builder.drop_file(&path).init()?;
        assert_eq!(door.launch_settings()?.drop_file, Some(path));
        let info = door.drop_file_info()?;
        assert_eq!(door.launch_info()?.format, info.format);
        assert!(info.extended);
        assert_eq!(info.remote_access, case == "ra2");
        let user = door.user()?;
        assert_eq!(user.password.expose(), b"secret");
        assert_eq!(user.login_security, 123456);
        if case == "qbbs" {
            assert_eq!(info.format, DropFileFormat::QuickBbs275);
            assert!(door.edit_user(|u| u.menu_depth = 21).is_err());
            door.edit_user(|u| {
                u.menu_depth = 20;
                u.menu_stack[20] = "MAIN".into();
            })?;
        } else if case == "ra2" {
            assert_eq!(info.format, DropFileFormat::RemoteAccess2);
            assert_eq!(*user.password_crc.expose(), i32::MIN);
            assert_eq!(*user.login_password_crc.expose(), i32::MAX);
            door.edit_user(|u| {
                u.password_crc = Secret::new(-902);
                u.login_password_crc = Secret::new(253);
            })?;
        } else {
            assert_eq!(info.format, DropFileFormat::ExitInfo);
            assert_eq!(user.login_password.expose(), b"orig");
            door.edit_user(|u| u.login_password = Secret::new(b"prev".to_vec()))?;
        }
        door.edit_user(|u| {
            u.login_security = 654321;
            u.password = Secret::new(b"edited".to_vec());
        })?;
        door.edit_system(|s| s.calls = 12345)?;
        door.finish()?;
        println!("completed {case}");
        return Ok(());
    }
    let long_path = format!("{}/door32.sys", "n".repeat(100));
    let mut door = match case.as_str() {
        "door32" => builder.native_args(["-D", &long_path]),
        "gap" => builder.drop_file("door.sys").max_time(45 * MINUTE),
        "local" => builder.args(["--node", "8", "--local"])?,
        "bbsdev" => builder.args(["--drop", "BBSDEV.DRP"])?,
        "doordrop" => builder,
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
            assert_eq!(door.launch_settings()?.drop_file, Some(long_path.into()));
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
            assert_eq!(door.drop_file_info()?.format, DropFileFormat::Gap);
            assert_eq!(user.password.expose(), b"unused");
            let password: String = Encoding::Cp437.decode(user.password.expose())?;
            assert_eq!(password, "unused");
            assert!(!format!("{user:?}").contains("unused"));
            door.edit_user(|u| {
                u.password = Secret::new(b"replacement".to_vec());
                u.security = 43;
                u.location = "Québec".into();
            })?;
            assert_eq!(door.user()?.security, 43);
            assert_eq!(door.user()?.location, "Québec");
            assert_eq!(user.security, 42);
            assert_eq!(terminal.rows, 30);
            assert_eq!(remaining, TimeRemaining::Finite(MINUTE * 45));
            assert_eq!(door.withheld_time()?, MINUTE * 15);
            door.set_time_remaining(MINUTE * 40)?;
        }
        "local" => {
            assert_eq!(system.node, 8);
            let info = door.drop_file_info()?;
            assert!(!info.extended && !info.remote_access);
            door.edit_user(|u| {
                u.name = "Mélanie".into();
                u.number = 31;
                u.net_credit = u32::MAX;
                u.login_security = -177;
                u.login_time = "07:40".into();
                u.login_password = Secret::new(vec![0xff, 97, 98]);
                u.password_crc = Secret::new(-123456789);
                u.login_password_crc = Secret::new(1245789);
                u.menu_stack[49] = "TEST".into();
                u.menu_depth = 50;
                u.address[2] = "Bât 4".into();
                u.flags[3] = 255;
                u.combined_record[199] = 128;
                u.protocol = 0xe0;
                u.expert = true;
                u.rip_version = 33;
                u.screen_width = 400;
                u.account_credit = 4_000_000_000;
            })?;
            let updated = door.user()?;
            assert_eq!(updated.name_bytes(), b"M\x82lanie");
            assert_eq!((updated.number, updated.net_credit), (31, u32::MAX));
            assert_eq!(updated.login_security, -177);
            assert_eq!(updated.login_time, "07:40");
            assert_eq!(updated.login_password.expose(), &[255, 97, 98]);
            assert_eq!(*updated.password_crc.expose(), -123456789);
            assert_eq!(*updated.login_password_crc.expose(), 1245789);
            for secret in ["123456789", "1245789", "255, 97, 98"] {
                assert!(!format!("{updated:?}").contains(secret));
            }
            assert_eq!(updated.menu_stack[49], "TEST");
            assert_eq!(updated.address[2], "Bât 4");
            assert_eq!(updated.flags[3], 255);
            assert_eq!(updated.combined_record[199], 128);
            assert_eq!(updated.protocol, 0xe0);
            assert!(updated.expert);
            assert_eq!(door.terminal()?.rip_version, 33);
            assert_eq!(door.terminal()?.columns, 400);
            assert_eq!(updated.account_credit, 4_000_000_000);
            assert!(door
                .edit_user(|u| {
                    u.security = 177;
                    u.address[2] = "x".repeat(51);
                })
                .is_err());
            assert!(door.edit_user(|u| u.menu_depth = 51).is_err());
            assert!(door
                .edit_user(|u| u.password = Secret::new(vec![65; 16]))
                .is_err());
            assert!(door.edit_user(|u| u.home_phone = "a\nb".into()).is_err());
            assert!(door.edit_user(|u| u.id = None).is_err());
            assert_eq!(updated, door.user()?);
            door.edit_system(|s| {
                s.name = "BBS".into();
                s.calls = i32::MAX;
                s.busy_per_day[6] = -30;
                s.busy_per_hour[23] = 19;
                s.event_start_time = "22:35".into();
                s.event_days = 0x7f;
                s.event_force = true;
            })?;
            let bbs = door.system()?;
            assert_eq!((bbs.name.as_str(), bbs.calls), ("BBS", i32::MAX));
            assert_eq!((bbs.busy_per_day[6], bbs.busy_per_hour[23]), (-30, 19));
            assert_eq!(bbs.event_start_time, "22:35");
            assert_eq!(bbs.event_days, 127);
            assert!(bbs.event_force);
            assert!(door.edit_system(|s| s.node = 1).is_err());
            assert_eq!(bbs, door.system()?);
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
        "doordrop" => {
            assert_eq!(door.drop_file_info()?.format, DropFileFormat::DoorDrop);
            assert_eq!(user.name, "Renée");
            assert_eq!(user.alias, "猫");
            assert_eq!(user.id.as_ref().unwrap().as_bytes(), b"Case-42");
            assert_eq!(user.security, 42);
            assert_eq!(system.name, "Café");
        }
        "bbsdev" => {
            assert_eq!(user.name, "Renée");
            assert_eq!(door.drop_file_info()?.format, DropFileFormat::BbsDev);
            door.edit_user(|u| u.name = "你好".into())?;
            assert_eq!(door.user()?.name_bytes(), "你好".as_bytes());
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
    #[cfg(windows)]
    let _guard = CALLER_FIXTURE.lock().unwrap();
    let f = Fixture::new("records");
    success(
        f.command("local")
            .env("BBSDEV_DRP", "ignored-relative-path"),
    );
    let node = f.0.join("n".repeat(100));
    fs::create_dir(&node).unwrap();
    let path = node.join("door32.sys");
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
    assert_eq!(rewritten.lines().nth(13), Some("replacement"));
    assert_eq!(rewritten.lines().nth(14), Some("43"));
    assert_eq!(rewritten.lines().nth(18), Some("55"));
    for case in ["cleanup", "both"] {
        fs::write(&path, &bytes).unwrap();
        success(&mut f.command(case));
        fs::remove_dir(&path).unwrap();
    }
    let path = f.0.join("Node.ini");
    let text = "[file]\nFILE_TIME=2026-10-31T12:00:00\nFILE_UTF8=1\n[system]\nSYS_SOFTWARE=Host\nSYS_NAME=Café\nSYS_OP=Jörg\nSYS_NODE_NUM=3\n[comm]\nCOMM_TYPE=local\n[user]\nUSER_REALNAME=Renée\nUSER_ALIAS=猫\nUSER_KEY=Case-42\n[terminal]\nTERM_TYPE=ansi\n[x-sbbs]\nX_SBBS_LEVEL=42\n";
    fs::write(&path, text).unwrap();
    success(f.command("doordrop").env("DOORDROP_INI", &path));
    assert_eq!(fs::read_to_string(&path).unwrap(), text);
    let path = f.0.join("BBSDEV.DRP");
    let text="1.0\nlocal\n\nRenée\n🔑:42\n100\n33\nY\nN\n1.332\n\nIBM437\nen-US\nBBS 1.0\nThe Café\nJörg\n65535\n7\nN\n";
    fs::write(&path, text).unwrap();
    success(f.command("bbsdev").env("BBSDEV_DRP", "ignored"));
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

#[test]
fn binary_records() {
    #[cfg(windows)]
    let _guard = CALLER_FIXTURE.lock().unwrap();
    let f = Fixture::new("binary-records");
    // Packed little-endian files. Check the actual disk offsets independently
    // of the native control block and its generated Rust declaration.
    let node = f.0.join("b".repeat(130));
    fs::create_dir(&node).unwrap();
    let path = node.join("exitinfo.bbs");
    for (case, size, password, level) in [
        ("classic", 476, 303, 437),
        ("qbbs", 902, 303, 437),
        ("ra2", 2363, 1210, 1295),
    ] {
        let mut record = vec![0; size];
        record[241..256].copy_from_slice(b"\x0eFixture Caller");
        record[if case == "ra2" { 691 } else { 373 }] = 42;
        record[password..password + 7].copy_from_slice(b"\x06secret");
        record[level..level + 4].copy_from_slice(&123456i32.to_le_bytes());
        if case == "ra2" {
            record[624..628].copy_from_slice(&i32::MIN.to_le_bytes());
            record[1313..1317].copy_from_slice(&i32::MAX.to_le_bytes());
        } else if case == "classic" {
            record[459..464].copy_from_slice(b"\x04orig");
        }
        fs::write(&path, record).unwrap();
        fs::write(
            node.join("dorinfo1.def"),
            "BBS\nTest\nSysop\nCOM0\n0\n0\nFixture\nCaller\nLab\n1\n42\n60\n",
        )
        .unwrap();
        success(&mut f.command(case));
        let record = fs::read(&path).unwrap();
        assert_eq!(&record[password..password + 7], b"\x06edited");
        assert_eq!(&record[level..level + 4], &654321i32.to_le_bytes());
        assert_eq!(&record[2..6], &12345i32.to_le_bytes());
        match case {
            "classic" => assert_eq!(&record[459..464], b"\x04prev"),
            "qbbs" => assert_eq!(&record[635..640], b"\x04MAIN"),
            "ra2" => {
                assert_eq!(&record[624..628], &(-902i32).to_le_bytes());
                assert_eq!(&record[1313..1317], &253i32.to_le_bytes());
            }
            _ => unreachable!(),
        }
    }
}

#[test]
fn inspect_before_init() -> Result<()> {
    use opendoors::DropRecord;
    #[cfg(windows)]
    let _guard = CALLER_FIXTURE.lock().unwrap();
    let f = Fixture::new("inspect");
    let path = f.0.join("Door32.Sys");
    let text = b"0\nunused\n0\nBBS\n2147483647\nRen\x82e\nRealDeuce\n42\n50\n1\n7\n";
    fs::write(&path, text)?;
    let order = [DropFileFormat::BbsDev, DropFileFormat::Door32];
    let renamed = f.0.join("alternate.data");
    fs::write(&renamed, text)?;
    let explicit = DropRecord::read(&renamed, DropFileFormat::Door32)?;
    assert_eq!(explicit.transport(), opendoors::DropTransport::Local);
    assert_eq!((explicit.handle(), explicit.baud_rate()), (None, Some(0)));
    assert_eq!(explicit.number, "2147483647");
    assert_eq!(explicit.source()?.baud.as_deref(), Some("0"));
    assert_eq!(DropRecord::find(&f.0, &order)?.path, path);
    assert!(matches!(
        DropRecord::detect(&path, Some(DropFileFormat::BbsDev)),
        Err(Error::DropFile {
            kind: opendoors::DropIssue::Mismatch,
            ..
        })
    ));
    let record = DropRecord::detect(&path, Some(DropFileFormat::Door32))?;
    assert_eq!(record.name, "Renée");
    assert_eq!(record.name_bytes, b"Ren\x82e");
    assert_eq!(record.number, "2147483647");
    assert_eq!(record.connection, "local");
    success(&mut f.command("inspect"));
    fs::write(
        &path,
        b"0\nunused\n0\nBBS\n2147483648\nA\nB\n42\n50\n1\n7\n",
    )?;
    assert!(matches!(
        DropRecord::detect(path, None),
        Err(Error::DropFile {
            kind: opendoors::DropIssue::Invalid,
            detail: "account number",
            ..
        })
    ));
    assert_eq!(record.alias, "RealDeuce");
    Ok(())
}

#[test]
fn companion_preflight() -> Result<()> {
    #[cfg(windows)]
    let _guard = CALLER_FIXTURE.lock().unwrap();
    let f = Fixture::new("wildcat");
    let path = f.0.join("door.sys");
    let mut fields = ["0"; 52];
    fields[0] = "COM0:STDIO";
    fields[3] = "2";
    fields[9] = "Caller";
    fields[18] = "41";
    fields[25] = "17";
    fs::write(&path, fields.join("\n"))?;
    let bad = f.0.join("SYSINFO.DAT");
    fs::write(&bad, "short")?;
    let record = opendoors::DropRecord::detect(&path, None)?;
    for builder in [
        Door::builder().drop_file(&path),
        Door::builder().drop_record(record).wildcat_companions(true),
    ] {
        assert!(
            matches!(builder.init(), Err(Error::DropFile {kind: opendoors::DropIssue::Invalid, path, ..}) if path==bad)
        );
    }
    Ok(())
}
