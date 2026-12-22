mod support;
use opendoors::{ConfigFile, Door, Encoding, Error, Result, TimeRemaining};
use std::{cell::RefCell, rc::Rc, time::Duration};

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent();
    match case.as_str() {
        "console" => {
            std::fs::write("game.cfg", "SwapPingDisable\n")?;
            assert!(matches!(
                Door::builder().native_args(["-N", "2\0"]).init(),
                Err(Error::InvalidParameter(_))
            ));
            #[cfg(unix)]
            assert!(matches!(
                Door::builder().win_main_args("-l").init(),
                Err(Error::Unsupported(_))
            ));
            let options = Rc::new(RefCell::new(Vec::new()));
            let copy = options.clone();
            let mut door = builder
                .config_file(ConfigFile::Default)
                .native_args([
                    "-c",
                    "game.cfg",
                    "/LOCAL",
                    "-USERNAME",
                    "Grace",
                    "Hopper",
                    "-TIMELEFT",
                    "42",
                    "-MAXTIME",
                    "27",
                    "-security",
                    "19",
                    "-N",
                    "5",
                    "-address",
                    "3f8",
                    "-irq",
                    "4",
                    "-nofifo",
                    "-nofossil",
                    "-cp437utf8",
                    "-g",
                    "N",
                    "-bbsname",
                    "Native",
                    "BBS",
                    "-telnetbinary",
                    "RX",
                    "-flag",
                    "-theme",
                    "Blue",
                    "Sky",
                ])
                .on_native_flag(|key| key == "-flag")
                .on_native_option(move |key, value| {
                    copy.borrow_mut().push((key.to_owned(), value.to_owned()))
                })
                .init()?;
            assert_eq!(&*options.borrow(), &[("-theme".into(), "Blue Sky".into())]);
            assert_eq!(door.config_file()?, Some("game.cfg".into()));
            assert!(door.legacy()?.swapping_disabled);
            assert_eq!(door.user()?.name, "Grace Hopper");
            assert_eq!(door.user()?.security, 19);
            assert_eq!(
                door.time_remaining()?,
                TimeRemaining::Finite(Duration::from_secs(27 * 60))
            );
            assert_eq!(door.system()?.node, 5);
            assert_eq!(door.system()?.name, "Native BBS");
            assert_eq!(door.terminal()?.encoding, Encoding::Utf8);
            assert!(!door.terminal()?.ansi);
            let serial = door.communications()?.serial;
            assert_eq!((serial.address, serial.irq), (0x3f8, 4));
            assert!(serial.disable_fifo && serial.disable_fossil);
            door.finish()?;
        }
        "socket" => {
            let listener = std::net::TcpListener::bind(("127.0.0.1", 0))?;
            let _peer = std::net::TcpStream::connect(listener.local_addr()?)?;
            let socket = listener.accept()?.0;
            #[cfg(unix)]
            let id = std::os::fd::AsRawFd::as_raw_fd(&socket).to_string();
            #[cfg(windows)]
            let id = std::os::windows::io::AsRawSocket::as_raw_socket(&socket).to_string();
            let mut door = builder
                .socket(socket)
                .native_args([
                    "-SOCKET",
                    &id,
                    "-B",
                    "38400",
                    "-port",
                    "COM2",
                    "-location",
                    "North",
                    "Pole",
                ])
                .init()?;
            assert_eq!(door.user()?.location, "North Pole");
            assert_eq!(door.line_settings()?.baud, 38400);
            assert_eq!(door.line_settings()?.port, Some(1));
            assert!(door.communications()?.uses_socket);
            door.finish()?;
        }
        "panic" => assert!(matches!(
            builder
                .local()
                .native_byte_args([b"-oops"])
                .on_native_flag(|_| panic!("flag"))
                .init(),
            Err(Error::CallbackPanicked)
        )),
        "invalid" => assert!(matches!(
            builder
                .local()
                .native_args(["-telnetbinary", "invalid"])
                .init(),
            Err(Error::InvalidParameter(_))
        )),
        "unowned" => assert!(matches!(
            builder.local().native_args(["-handle", "42"]).init(),
            Err(Error::InvalidParameter(_))
        )),
        "help" => {
            builder
                .native_args(["-?"])
                .native_help("ignored")
                .on_native_help(|| println!("custom help"))
                .init()?;
            unreachable!()
        }
        "text" => {
            builder
                .native_args(["-help"])
                .native_help("custom text")
                .init()?;
            unreachable!()
        }
        _ => unreachable!(),
    }
    println!("completed");
    Ok(())
}

#[test]
fn native_command_lines() {
    let fixture = support::Fixture::new("native-args");
    for case in ["console", "socket", "panic", "invalid", "unowned"] {
        support::success(&mut fixture.command(case));
    }
    let help = support::run(&mut fixture.command("help"));
    assert!(help.status.success() && String::from_utf8_lossy(&help.stdout).contains("custom help"));
    #[cfg(unix)]
    {
        let text = support::run(&mut fixture.command("text"));
        assert_eq!(text.status.code(), Some(1));
        assert!(String::from_utf8_lossy(&text.stdout).contains("custom text"));
    }
}
