use opendoors::{Color, Connection, Door, Error, LaunchOverrides, Result, TimeRemaining};
use std::time::Duration;

fn main() -> Result<()> {
    let scenario = std::env::var("CASE").unwrap();
    if scenario=="editor" {
        use std::io::Read;
        use opendoors::{LocalTerminal,Key};
        let mut t=LocalTerminal::open()?;
        assert_eq!(t.size()?,(80,24));
        let mut frame=opendoors::Canvas::new(1,1)?;
        frame.put(0,0,opendoors::Glyph{character:'♔',width:1,attribute:14,foreground:213,background:4})?;
        assert!(!t.canvas_capabilities(&mut frame, Default::default())?.indexed);
        t.present(&mut frame,opendoors::CanvasMode{utf8:true,indexed:true,wide:false},(4,2))?;
        for expected in [Key::Up, Key::Char('é')] {
            loop { if let Some(k)=t.poll()? {assert_eq!(k,expected);break;} }
        }
        t.close()?;
        drop(LocalTerminal::open()?);
        std::io::stdin().read_exact(&mut [0])?;
        return Door::builder().local().silent().init()?.finish()
    }
    if scenario == "handle" {
        let fd = std::env::args().next_back().unwrap().parse().unwrap();
        assert!(opendoors::DoorBuilder::is_stream_socket(fd));
        assert!(!opendoors::DoorBuilder::is_stream_socket(2));
    }
    use opendoors::{FileLock, LockMode::*};
    let lock =
        |path: &str, mode, ms| FileLock::acquire(path, mode, Some(Duration::from_millis(ms)), opendoors::LockStrategy::Portable);
    let held = if scenario == "lost" {
        FileLock::acquire("Ω.lck", Shared, Some(Duration::ZERO), opendoors::LockStrategy::Native)?.release()?;
        assert!(FileLock::try_acquire("game.lck", Exclusive, opendoors::LockStrategy::Portable)?.is_none());
        lock("game.lck", Shared, 0)?.release()?;
        assert!(matches!(
            lock("game.lck", Exclusive, 25),
            Err(Error::Timeout)
        ));
        Some((
            lock("player.lck", Exclusive, 0)?,
            lock("scores.lck", Exclusive, 0)?,
        ))
    } else {
        None
    };
    let mut overrides = LaunchOverrides::default();
    if scenario == "lost" {
        overrides.security = Some(18);
    }
    if scenario == "application" {
        let mut args = std::env::args_os().skip(1);
        assert_eq!(args.next().unwrap(), "--maintain");
        assert!(matches!(
            Door::builder().args(args),
            Err(Error::HelpRequested)
        ));
        println!("--maintain {}", opendoors::USAGE);
        return Ok(());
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
    let policy = std::env::var("OD_TEST_POLICY").unwrap_or_default();
    if policy == "primary" {
        builder = builder.wildcat_companions(false);
    } else if policy.starts_with("readonly") {
        builder = builder.drop_file_writeback(false).initial_rip_clear(false);
    } else if policy.starts_with("local-") {
        builder = builder
            .local_stdio(true)
            .eof_policy(if policy == "local-eof" { opendoors::EofPolicy::Disconnect } else { opendoors::EofPolicy::ConnectionDefault })
            .drop_file_writeback(false);
    } else if scenario == "stdio" {
        builder = builder.port(0);
    }
    if scenario == "services" {
        builder = builder.deferred_log_file("session.log");
    }
    let chat_events = std::sync::Arc::new(std::sync::Mutex::new(String::new()));
    if scenario == "chat" {
        let start = chat_events.clone();
        let end = chat_events.clone();
        builder = builder.hooks(opendoors::Hooks {
            before_chat: Some(Box::new(move || {
                start.lock().unwrap().push_str("start");
                opendoors::ChatDecision::Cancel
            })),
            after_chat: Some(Box::new(move || end.lock().unwrap().push_str("end"))),
            ..Default::default()
        });
    }
    if matches!(scenario.as_str(), "identity" | "bbsdev" | "doordrop") {
        use opendoors::{DropFileFormat, DropRecord, Encoding};
        let path = std::env::args_os().nth(3).unwrap();
        assert!(DropRecord::detect(&path, Some(DropFileFormat::DorInfo)).is_err());
        let r = if scenario == "identity" {
            assert!(
                matches!(DropRecord::detect(".",None),Err(Error::DropFile{kind:opendoors::DropIssue::Ambiguous,..}))
            );
            let blank = opendoors::DropOptions::default()
                .allow_blank_account(true)
                .read("blank.dat", DropFileFormat::Door32)
                .unwrap();
            assert!(blank.id.is_empty() && blank.number.is_empty());
            assert_eq!(blank.endpoint, "é");
            assert_eq!(blank.handle(), None);
            use opendoors::DropIssue;
            assert!(matches!(
                DropRecord::detect(".", None),
                Err(Error::DropFile {
                    kind: DropIssue::Ambiguous,
                    ..
                })
            ));
            assert!(matches!(
                DropRecord::find(".", &[DropFileFormat::BbsDev, DropFileFormat::Door32]),
                Err(Error::DropFile {
                    kind: DropIssue::Invalid,
                    ..
                })
            ));
            let r = DropRecord::find(
                ".",
                &[
                    DropFileFormat::DorInfo,
                    DropFileFormat::Door32,
                    DropFileFormat::BbsDev,
                ],
            )?;
            assert!(r.path.ends_with("door32.sys"));
            r
        } else {
            let format = if scenario == "bbsdev" {
                DropFileFormat::BbsDev
            } else {
                DropFileFormat::DoorDrop
            };
            let r = DropRecord::read("caller.data", format)?;
            std::fs::remove_file("caller.data")?;
            r
        };
        assert_eq!(r.node, "7");
        if scenario == "identity" {
            assert_eq!(r.format, DropFileFormat::Door32);
            assert_eq!(r.encoding, Encoding::Cp437);
            assert_eq!(
                (&*r.name, &*r.alias, &*r.number, &*r.connection),
                ("RealDeuce", "MixedCASE", "65553", "telnet")
            );
        } else if scenario == "bbsdev" {
            assert_eq!(
                r.name,
                "Caller with original UTF-8 spelling beyond 36 bytes 🔑"
            );
            assert_eq!(r.id, "🔑:7");
            assert_eq!(r.encoding, Encoding::Utf8);
        } else {
            assert_eq!(r.id, "ID-7");
        }
        std::fs::remove_file(path).unwrap();
        let original = r.name.clone();
        let saved = r.source()?;
        if scenario == "identity" {
            assert_eq!(r.transport(), opendoors::DropTransport::Telnet);
            assert_eq!((r.handle(), r.baud_rate()), (Some(0), Some(38400)));
        }
        assert_eq!(saved.name, original);
        assert_eq!(saved.security.as_deref(), Some("42"));
        assert_eq!(saved.ansi, Some(true));
        if scenario == "identity" {
            assert_eq!(saved.baud.as_deref(), Some("38400"));
            assert_eq!(saved.local_display, None);
        } else if scenario == "bbsdev" {
            assert_eq!(saved.local_display, Some(false));
            assert_eq!(saved.baud, None);
            assert_eq!(saved.rows.as_deref(), Some("25"));
        } else {
            assert_eq!(saved.seconds.as_deref(), Some("115"));
            assert_eq!(saved.rows, None);
        }
        builder = builder.drop_record(r);
    }
    if matches!(scenario.as_str(), "dorinfo" | "gap") {
        use opendoors::{DropFileFormat, DropRecord};
        let (format, node, name) = if scenario == "dorinfo" {
            (DropFileFormat::DorInfo, "10", "CaLLeR")
        } else {
            (DropFileFormat::Gap, "7", "Caller")
        };
        let r = DropRecord::detect(std::env::args_os().nth(3).unwrap(), Some(format))?;
        assert_eq!((&*r.node, &*r.name), (node, name));
        if scenario == "dorinfo" {
            std::fs::remove_file(&r.path).unwrap();
        }
        builder = builder.drop_record(r);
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
        {
            let mut ticket = d.request_reservation("Players")?;
            assert_eq!(
                ticket.wait_until(Duration::ZERO)?,
                opendoors::ReservationStatus::Pending
            );
        }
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
        let info = d.launch_info()?;
        assert_eq!(info.format, opendoors::DropFileFormat::Door32);
        assert!(!info.local && !info.has_source_key && info.source_number == "65553" && info.source_id == info.source_number);
        assert_eq!(
            opendoors::Terminal::fit_text("Rene\u{301}e李", 6, Some(b'?')),
            "Renée?"
        );
        assert_eq!(
            opendoors::Terminal::fit_text("Rene\u{301}e", 5, None),
            "Renée"
        );
        assert_eq!(
            opendoors::Terminal::fit_text(" \x1bR\0enée\x7f🔑! ", 5, None),
            "Renée"
        );
        assert_eq!(u.display_name(), "Mixedcase");
        assert!(t.fits(80, 23) && !t.fits(80, 24));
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
        let baseline = d.screen_generation()?;
        assert!(d.physical_size()?.is_none());
        d.poll()?;
        assert_eq!(d.screen_generation()?, baseline);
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
        let updated = d.screen_generation()?;
        assert_eq!(updated.0, baseline.0);
        assert_ne!(updated.1, baseline.1);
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
    if scenario == "services" {
        d.open_log()?;
        d.log("Vote recorded 100%")?;
        d.run_command("printf audit > child.txt; exit 3")?;
        let program = opendoors::Program::new("/bin/sh")
            .args(["-c", "exit $RESULT"])
            .environment([("RESULT", "7")]);
        assert_eq!(d.run_program(&program)?, 7);
    }
    if scenario == "menu" {
        d.send_file("banner")?;
        d.send_file_section("parts.asc", "TWO")?;
        d.list_files("FILES.BBS")?;
    }
    if scenario == "operator" {
        use opendoors::{BitmapMode, Personality, StatusLine};
        assert!(matches!(
            d.open_bitmap(BitmapMode::new(32, 24, 2)),
            Err(Error::Unsupported(_))
        ));
        assert!(matches!(
            d.set_personality(Personality::Standard),
            Err(Error::Unsupported(_))
        ));
        assert!(matches!(
            d.set_status_line(StatusLine::Normal),
            Err(Error::Unsupported(_))
        ));
    }
    if scenario == "bitmap" {
        d.set_silent(false)?;
    }
    if scenario == "geometry" || scenario == "identity" {
        use opendoors::SizeSource;
        let g = d.geometry()?;
        assert!(g.fits(g.columns,g.rows) && !g.fits(0,1));
        assert!(opendoors::HEADER_VERSION >= (6, 5, 0));
        let want = if scenario == "geometry" {
            (100, 23, SizeSource::Supplied)
        } else {
            (80, 25, SizeSource::Assumed)
        };
        assert_eq!((g.columns, g.rows, g.row_source), want);
        assert_eq!(
            (g.page_length, g.page_source, g.column_source),
            (23, want.2, want.2)
        );
    }
    d.print("Renée `%> ")?;
    if scenario.starts_with("page-") {
        let data=b"A\r\nB\nC\r\nD\rE\n\x0cF\r";
        for i in 0..=data.len() {
            let mut p=opendoors::Pager::default();
            for chunk in [&data[..i], &[], &data[i..]] {
                assert_eq!(d.page_chunk(&mut p,chunk)?,chunk.len());
            }
            d.finish_page(&mut p)?;
            d.finish_page(&mut p)?;
        }
    }
    if scenario == "pager" {
        use opendoors::Pager;
        let mut page = Pager {
            rows: 2,
            lines: 1,
            ..Default::default()
        };
        let data = std::fs::read("ref.txt").unwrap();
        let mut rest = &data[..];
        assert_eq!(d.page_chunk(&mut page, b"A\r")?, 2);
        while !rest.is_empty() {
            let n = d.page_chunk(&mut page, rest)?;
            if n == 0 {
                match d.pause("More?", Default::default())? {
                    'q' => break,
                    '=' => page.rows = 0,
                    _ => {}
                }
                page.lines = 0;
            }
            rest = &rest[n..];
        }
        assert!(rest.is_empty() && page.rows == 0);
        page = Pager {
            rows: 1,
            ..Default::default()
        };
        assert_eq!(d.page_chunk(&mut page, b"E\nskip")?, 2);
        assert_eq!(d.pause("End?", Default::default())?, 'q');
    }
    if scenario == "on-demand" {
        let mut p = opendoors::ChoicePage::new(65539, 2);
        p.first = 65536;
        p.label_attribute = 4;
        p.prompt_attribute = 2;
        p.previous = "< ".into();
        p.next = "> ".into();
        p.quit = "Q".into();
        d.set_attribute(7)?;
        loop {
            let labels: &[&str] = if p.first == 65536 { &["A","B"] } else { &["C"] };
            let (index, selected) = d.select_page(labels, &p, Default::default())?.unwrap();
            p.first = index;
            if selected { break; }
        }
        assert_eq!(p.first, 65538);
        assert!(d.select_page(&["C"], &p, Default::default())?.is_none());
    }
    if scenario == "choices" {
        let items = ["One", "Two", "Three"];
        let o = opendoors::ReadOptions::default();
        assert_eq!(d.pause("Any?", Default::default())?, '\0');
        assert_eq!(d.pause("Enter?", opendoors::PauseOptions { enter_only: true, ..Default::default() })?, '\r');
        assert_eq!(d.select(&items, 2, o)?, Some(2));
        assert_eq!(d.select(&items[..1], 1, o)?, None);
    }
    if scenario == "frame" {
        while !d.key_pending()? {
            d.sleep(Duration::from_millis(1))?;
        }
        assert!(d.poll_input()?.is_none());
        d.print("!")?;
        for _ in 0..10 {
            d.sleep(Duration::from_millis(10))?;
            d.poll()?;
        }
        let e = d.poll_input()?.unwrap();
        assert_eq!(e.event.key, opendoors::Key::Up);
        assert!(e.arrival + Duration::from_millis(30) <= d.elapsed()?);
        assert_eq!(
            d.poll_input()?.unwrap().event.key,
            opendoors::Key::Char('🔑')
        );
        for _ in 0..30 {
            d.sleep(Duration::from_millis(10))?;
            d.poll()?;
        }
        d.print("?")?;
        for _ in 0..10 {
            d.sleep(Duration::from_millis(10))?;
            d.poll()?;
        }
        for c in "\x1b[A".chars() {
            assert_eq!(d.poll_input()?.unwrap().event.key, opendoors::Key::Char(c));
        }
        assert!(matches!(d.poll_input(), Err(opendoors::Error::Encoding)));
        let e = d.poll_input()?.unwrap();
        assert_eq!(e.event.key, opendoors::Key::Char('X'));
        assert!(e.arrival >= Duration::from_millis(250));
    }
    if scenario=="canvas" {
        use opendoors::{Canvas,CanvasMode,Glyph,Destination::*};
        let mut c=Canvas::new(3,1)?;
        let mode=CanvasMode{utf8:true,indexed:true,wide:true};
        let g=Glyph{character:'é',width:1,attribute:14,foreground:213,background:4};
        let caps=d.canvas_capabilities(&mut c,Remote,mode)?;
        assert!(caps.unicode && caps.wide && caps.indexed && !caps.bmp_only);
        c.put(0,0,g)?;
        c.put(1,0,Glyph{character:'丁',width:2,..g})?;
        d.present(&mut c,Remote,mode, (0, 0))?;
        d.present(&mut c,Remote,mode, (0, 0))?;
        d.present(&mut c,Remote,mode,(40,12))?;
        d.present(&mut c,Remote,mode,(40,12))?;
        d.present(&mut c,Remote,mode,(98,39))?;
        d.present(&mut c,Remote,mode,(65535,65535))?;
        d.present(&mut c,Remote,mode, (0, 0))?;
        c.put(1,0,Glyph{character:'X',..g})?;
        d.present(&mut c,Remote,mode, (0, 0))?;
        c.put(0,0,Glyph{character:'\u{a0}',..g})?;
        d.present(&mut c,Remote,CanvasMode::default(), (0, 0))?;
        c.invalidate(Local)?;
        d.present(&mut c,Remote,CanvasMode::default(), (0, 0))?;
        c.invalidate(Remote)?;
        d.present(&mut c,Remote,CanvasMode::default(), (0, 0))?;
        d.print("!")?;
        d.present(&mut c,Remote,CanvasMode::default(), (0, 0))?;
    }
    if scenario == "batch" || scenario == "batch-plain" {
        if d.supports_color()? {
            d.set_attribute(7)?;
        }
        d.print("|")?;
        let runs = [("A", 4), ("%", 4), ("B", 2)];
        for (text, attr) in runs {
            d.print_literal(text, attr)?;
        }
        d.print("!|")?;
        d.print_batch(&runs)?;
        d.print("!")?;
    }
    if scenario == "literal" || scenario == "fallback" {
        let graphics = scenario == "literal";
        assert_eq!(d.supports_color()?, graphics);
        assert_eq!(d.supports_cursor()?, graphics);
        if graphics {
            d.set_attribute(14)?;
        }
        d.print_literal("\x60red\x60%é", 4)?;
        assert_eq!(d.pause("Go?", opendoors::PauseOptions { inline: true, attribute: Some(4), ..Default::default() })?, 'x');
        d.print("!")?;
    }
    if scenario == "integer" {
        let o = opendoors::ReadOptions::default();
        assert_eq!(d.read_int(5..=20, None, Some("!"), { let mut opts = o; opts.invalid_attribute = Some(14); opts })?, Some(18));
        assert_eq!(d.read_int(5..=20, Some(11), None, o)?, Some(11));
        assert_eq!(d.read_int(i32::MIN..=0, None, None, o)?, Some(i32::MIN));
    }
    if scenario.ends_with("-warning") {
        d.set_door_messages(Some("[warn]"), None)?;
        d.set_door_time_limit(Duration::from_secs(10), Duration::from_secs(9))?;
        let mut o = opendoors::ReadOptions::default();
        o.discard = true;
        o.echo = scenario != "silent-warning";
        if scenario == "mask-warning" {
            o.mask = b'*';
        }
        assert_eq!(d.read_cp437(2, o)?, Some(b"aX".to_vec()));
        o = opendoors::ReadOptions::default();
        o.controls = true;
        assert_eq!(d.read_char(o)?, Some('\x08'));
        assert_eq!(d.read_char(o)?, Some('\x05'));
    }
    if scenario == "prompt" {
        use opendoors::ReadOptions;
        let mut o = ReadOptions::default();
        o.deadline = Some(Duration::ZERO);
        assert!(matches!(d.read_line_with(8, o), Err(Error::Timeout)));
        o.deadline = None;
        assert_eq!(d.read_line_with(8, o)?.as_deref(), Some("pasS"));
        d.print("|")?;
        o.echo = true;
        o.mask = b'*';
        assert_eq!(d.read_cp437(8, o)?, Some(vec![0x82]));
        o = ReadOptions::default();
        assert_eq!(d.read_line_with(4, o)?.as_deref(), Some("🔑"));
        o.echo = true;
        o.newline = true;
        assert_eq!(d.answer_with("PQ", Some('P'), o)?, Some('P'));
        o = ReadOptions::default();
        assert_eq!(d.read_char(o)?, Some('🔑'));
        o.cp437_only = true;
        o.echo = true;
        assert_eq!(d.read_char(o)?, Some('é'));
        o.echo = false;
        o.controls = true;
        assert_eq!(d.read_char(o)?, Some('\x08'));
        o = ReadOptions::default();
        assert_eq!(d.read_char(o)?, Some('a'));
        assert_eq!(d.answer_with("PQ", None, o)?, Some('Q'));
        o.cancel = 3;
        assert_eq!(d.read_line_with(8, o)?, None);
        for key in ['\r', '🔑'] {
            o.cancel = key as u32;
            assert_eq!(d.read_line_with(8, o)?, None);
        }
    }
    if scenario == "bitmap" {
        let mut bitmap = d.open_bitmap(opendoors::BitmapMode::new(32, 24, 2))?;
        let mut pixels = [0; 32 * 24];
        pixels[0] = 1;
        bitmap.present(&pixels, 32, &[[0, 0, 0], [255, 255, 255]])?;
        bitmap.set_pointer_visible(false)?;
        bitmap.set_pointer_visible(true)?;
        bitmap.wait(opendoors::InputWait::Poll)?;
    }
    if scenario == "chat" {
        let mut policy = d.session_policy()?;
        policy.page.policy = opendoors::PagePolicy::Never;
        d.set_session_policy(policy)?;
        assert!(!d.can_page()?);
        policy.page.policy = opendoors::PagePolicy::Hours;
        policy.page.end_minute = policy.page.start_minute;
        d.set_session_policy(policy)?;
        assert!(d.can_page()?);
        d.page_sysop()?;
        d.chat()?;
        assert_eq!(*chat_events.lock().unwrap(), "startend");
        assert!(!d.chat_active()?);
    }
    if scenario == "menu" {
        use opendoors::{MenuResult, MenuWait, PopupMenu, PopupResult};
        assert_eq!(
            d.hotkey_menu("menu.asc", b"Q", MenuWait::Wait)?,
            MenuResult::Selected(b'Q')
        );
        assert_eq!(
            d.popup_menu(PopupMenu::new(0, 0, &["^Alpha", "^Beta"]))?,
            PopupResult::Selected(1)
        );
    }
    if scenario == "screen" {
        use opendoors::{Rect, WindowStyle};
        d.clear_screen()?;
        let local = d.save_local_screen()?;
        d.restore_local_screen(&local)?;
        assert!(!d.try_set_cursor(40, 0)?);
        assert!(d.try_set_cursor(1, 0)?);
        d.print("AB")?;
        assert_eq!(d.cursor()?, (1, 2));
        let cells = d.read_cells(Rect::new(0, 1, 1, 1))?;
        d.scroll(Rect::new(0, 0, 4, 3), 1)?;
        assert_eq!(d.cell(0, 0)?.character, 'A');
        d.with_window(Rect::new(0, 0, 15, 6), "Box", WindowStyle::default(), |d| {
            assert_ne!(d.cell(0, 0)?.character, 'A');
            Ok(())
        })?;
        assert_eq!(d.cell(0, 0)?.character, 'A');
        d.draw_box(Rect::new(1, 4, 9, 9))?;
        let area = Rect::new(90, 30, 91, 30);
        d.write_cells(area, &cells)?;
        assert!(d.screen_snapshot_size()? > 4004);
        let screen = d.save_screen()?;
        d.set_cursor(30, 90)?;
        d.clear_line()?;
        assert_eq!(d.cell(30, 90)?.character, ' ');
        d.restore_screen(&screen)?;
        assert_eq!(d.read_cells(area)?, cells);
    }
    if scenario == "render" {
        use opendoors::{Destination::Both, Encoding::Cp437};
        let cp = Cp437.encode_with("é雪", Some(b'?'));
        assert_eq!(cp, b"\x82?");
        assert_eq!(Cp437.decode(&cp)?, "é?");
        assert_eq!(d.parse_color("bright red on blue")?, 0x1c);
        d.clear_screen()?;
        d.print_colored("`bright red on blue`100%")?;
        d.repeat('é', 2)?;
        d.write_encoded(b"X", Both)?;
        assert_eq!(
            (d.cell(0, 3)?.character, d.cell(0, 3)?.attribute),
            ('%', 0x1c)
        );
        assert_eq!(
            (d.cell(0, 4)?.character, d.cell(0, 6)?.character),
            ('é', 'X')
        );
        for fragment in [b"\x1b[3;".as_slice(), b"2", b"HYZ"] {
            d.write_emulated(fragment, Both)?;
        }
        assert_eq!(
            (d.cell(2, 1)?.character, d.cell(2, 2)?.character),
            ('Y', 'Z')
        );
    }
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
    if scenario == "deadline" {
        d.set_door_messages(None, Some("Done!"))?;
        assert!(matches!(
            d.set_door_deadline(Duration::ZERO, Duration::ZERO),
            Err(Error::SessionEnded)
        ));
    } else if scenario == "limit" || scenario == "hostcut" {
        use opendoors::TimeSource;
        let limit = scenario == "limit";
        d.set_door_time_limit(Duration::from_secs(10), Duration::ZERO)?;
        d.clear_door_deadline()?;
        assert_eq!(
            d.time_budget()?.source,
            if limit {
                TimeSource::Startup
            } else {
                TimeSource::Host
            }
        );
        if !policy.is_empty() {
            d.set_door_messages(Some("5% left"), Some("Out!"))?;
            let end = d.elapsed()? + Duration::from_secs(2);
            d.set_door_deadline(end, Duration::from_secs(1))?;
        } else {
            d.set_door_time_limit(
                Duration::from_secs(if limit { 2 } else { 10 }),
                Duration::from_secs(1),
            )?;
        }
        let budget = d.time_budget()?;
        assert!(budget.sampled_at <= d.elapsed()?);
        assert_eq!(
            budget.source,
            if limit {
                TimeSource::Door
            } else {
                TimeSource::Host
            }
        );
        assert_eq!(
            budget.remaining,
            Duration::from_secs(if limit { 2 } else { 1 })
        );
        assert_eq!(d.time_remaining()?, TimeRemaining::Finite(left));
        if limit {
            d.set_time_remaining(Duration::from_secs(15 * 60))?;
        }
        assert!(matches!(d.page_sysop(), Err(Error::SessionEnded)));
    } else if scenario == "idle" || scenario == "expired" {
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
    } else if scenario == "poll-close" {
        let mut expected = ['x', '\x1b'].into_iter();
        loop {
            match d.poll_input() {
                Err(Error::SessionEnded) => break,
                Err(err) => return Err(err),
                Ok(None) => (),
                Ok(Some(input)) => assert_eq!(
                    input.event.key,
                    opendoors::Key::Char(expected.next().unwrap())
                ),
            }
        }
        assert!(expected.next().is_none());
    } else if scenario == "lost" || scenario == "notify" || policy == "local-eof" {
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
    assert_eq!(opendoors::writeback_info().unwrap().code, 0);
    let x = opendoors::exit_info().unwrap();
    if let Some((player, scores)) = held {
        assert!(matches!(lock("player.lck", Shared, 0), Err(Error::Timeout)));
        lock("game.lck", Exclusive, 250)?.release()?;
        player.release()?;
        drop(scores);
    }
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
