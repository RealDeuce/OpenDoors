//! Run native sessions in their own processes, including intentional panics.
use opendoors::{Door, DoorBuilder, Error, Result};
use std::process::{Command, Stdio};
use std::time::{Duration, Instant};

fn local() -> DoorBuilder {
    Door::builder().local().silent()
}

fn check_rejected() {
    assert!(matches!(local().init(), Err(Error::AlreadyInitialized)));
}

unsafe extern "C" fn request_exit() {
    // SAFETY: Invoked synchronously by the C kernel, with no Rust callback
    // context. V6 supports a deferred return from nested shutdown.
    unsafe {
        opendoors_sys::od_control.od_ker_exec = None;
        opendoors_sys::od_exit(23, 0);
    }
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let mut expected_error = 0;
    match case.as_str() {
        "fatal" => {
            let _ = Door::builder().silent().init();
            panic!("native startup unexpectedly returned");
        }
        "parser" => {
            let mut name = *b"door\0";
            let mut option = *b"-node\0";
            let mut args = [
                name.as_mut_ptr().cast(),
                option.as_mut_ptr().cast(),
                std::ptr::null_mut(),
            ];
            // SAFETY: Standalone native parser test with writable argv and no
            // live wrapper. This missing value is documented to exit with 1.
            unsafe {
                #[cfg(windows)]
                opendoors_sys::od_parse_cmd_line_cons(2, args.as_mut_ptr());
                #[cfg(unix)]
                opendoors_sys::od_parse_cmd_line(2, args.as_mut_ptr());
            }
            panic!("native parser unexpectedly returned");
        }
        "local_defaults" => {
            let door = local().init()?;
            // SAFETY: Serialized inspection of the active native session.
            let (ansi, minutes) = unsafe {
                let ptr = opendoors_sys::od_control_get();
                ((*ptr).user_ansi, (*ptr).user_timelimit)
            };
            assert_eq!((ansi, minutes), (1, 60));
            door.finish()?;
        }
        "kernel_exit" | "input_exit" => {
            let mut door = local().init()?;
            door.poll()?;
            // SAFETY: Exclusive access, static callback and writable event.
            // Exercise the same public hook as the native lifecycle suite.
            unsafe {
                opendoors_sys::od_control.od_ker_exec = Some(request_exit);
                if case == "input_exit" {
                    assert!(matches!(
                        door.read_event_timeout(Duration::from_secs(1)),
                        Err(Error::SessionEnded)
                    ));
                    // A nested exit can set ERR_GENERALFAILURE while C unwinds
                    // the pending input wait. Later Rust calls must preserve it.
                    expected_error =
                        std::ptr::addr_of!(opendoors_sys::od_control.od_error).read_unaligned();
                    assert!(
                        expected_error == 0
                            || expected_error == opendoors_sys::ERR_GENERALFAILURE as i16
                    );
                }
            }
            assert!(matches!(door.poll(), Err(Error::SessionEnded)));
            assert!(matches!(door.poll(), Err(Error::SessionEnded)));
            door.finish()?;
        }
        "finish" => {
            let door = local().init()?;
            check_rejected();
            door.finish()?;
        }
        "hangup" => local().init()?.hangup()?,
        "drop" => drop(local().init()?),
        "run" => assert_eq!(local().run(|_| Ok(27))?, 27),
        "error" => {
            let result = local().run(|_| -> Result<()> { Err(Error::Unsupported("test")) });
            assert!(matches!(result, Err(Error::Unsupported("test"))));
        }
        "panic" => {
            let result = std::panic::catch_unwind(|| {
                local().run(|_| -> Result<()> { panic!("intentional unwind") })
            });
            assert!(result.is_err());
        }
        "forget" => std::mem::forget(local().init()?),
        "race" => {
            let barrier = std::sync::Barrier::new(8);
            let winners = std::thread::scope(|scope| {
                let threads: Vec<_> = (0..8)
                    .map(|_| {
                        scope.spawn(|| {
                            barrier.wait();
                            match local().init() {
                                Ok(door) => {
                                    door.finish().unwrap();
                                    1
                                }
                                Err(Error::AlreadyInitialized) => 0,
                                Err(err) => panic!("unexpected error {err}"),
                            }
                        })
                    })
                    .collect();
                threads
                    .into_iter()
                    .map(|t| t.join().unwrap())
                    .sum::<usize>()
            });
            assert_eq!(winners, 1);
        }
        _ => panic!("unknown scenario"),
    }
    check_rejected();
    if case != "forget" {
        // SAFETY: No live session or competing caller. This native lifecycle
        // probe tests the documented rejection after shutdown in isolation.
        unsafe {
            let error = std::ptr::addr_of!(opendoors_sys::od_control.od_error).read_unaligned();
            assert_eq!(error, expected_error, "stale failure or duplicate shutdown");
            assert!(opendoors_sys::od_control_get().is_null());
        }
    }
    println!("completed {case}");
    Ok(())
}

#[test]
fn one_session_per_process() {
    for case in [
        "kernel_exit",
        "input_exit",
        "local_defaults",
        "fatal",
        "parser",
        "finish",
        "hangup",
        "drop",
        "run",
        "error",
        "panic",
        "forget",
        "race",
    ] {
        let mut command = Command::new(std::env::current_exe().unwrap());
        if case == "fatal" {
            command.env("BBSDEV_DRP", "invalid-relative-path");
        } else {
            command.env_remove("BBSDEV_DRP");
        }
        let mut process = command
            .args(["--exact", "child", "--nocapture"])
            .env("RUST_DOOR_SCENARIO", case)
            .env("OPENDOORS_LOCAL_DISPLAY", "off")
            .stderr(Stdio::piped())
            .stdin(Stdio::null())
            .stdout(Stdio::piped())
            .spawn()
            .unwrap();
        let start = Instant::now();
        while process.try_wait().unwrap().is_none() {
            if start.elapsed() > Duration::from_secs(10) {
                let _ = process.kill();
                let _ = process.wait();
                panic!("{case} hung");
            }
            std::thread::sleep(Duration::from_millis(10));
        }
        let result = process.wait_with_output().unwrap();
        let text = String::from_utf8_lossy(&result.stdout);
        let errors = String::from_utf8_lossy(&result.stderr);
        if case == "fatal" || case == "parser" {
            assert_eq!(result.status.code(), Some(1), "{case}: {text} {errors}");
            if case == "parser" {
                assert!(text.contains("Missing parameter"));
            } else {
                assert!(errors.contains("BBSDEV.DRP"));
            }
            continue;
        }
        assert!(
            result.status.success() && text.contains(&format!("completed {case}")),
            "{case} exited {}: {text} {errors}",
            result.status
        );
    }
}
