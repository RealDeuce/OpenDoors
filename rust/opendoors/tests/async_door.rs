#![cfg(feature = "async")]
#[path = "support/socket.rs"]
mod socket;
mod support;

use opendoors::{AsyncDoor, Door, Error, Hooks, Key, Result};
use std::{
    future::Future,
    io::Write,
    pin::pin,
    sync::{
        atomic::{AtomicUsize, Ordering},
        Arc,
    },
    task::{Context, Poll, Wake, Waker},
    thread,
    time::Duration,
};
use support::{success, Fixture};

struct Notify(thread::Thread);
impl Wake for Notify {
    fn wake(self: Arc<Self>) {
        self.0.unpark();
    }
}
fn block_on<T>(f: impl Future<Output = T> + Send) -> T {
    let waker = Waker::from(Arc::new(Notify(thread::current())));
    let mut f = pin!(f);
    loop {
        if let Poll::Ready(value) = f.as_mut().poll(&mut Context::from_waker(&waker)) {
            return value;
        }
        thread::park();
    }
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    if case == "idle_error" {
        let (tx, rx) = std::sync::mpsc::channel();
        let mut d = block_on(AsyncDoor::open(move || {
            let ready = std::rc::Rc::new(std::cell::Cell::new(false));
            let armed = ready.clone();
            let hooks = Hooks {
                kernel: Some(Box::new(move || {
                    if armed.replace(false) {
                        tx.send(()).unwrap();
                        panic!("idle hook");
                    }
                })),
                ..Default::default()
            };
            let b = Door::builder().local().silent().hooks(hooks);
            #[cfg(unix)]
            let b = b.host_managed_sighup(true);
            let door = b.init()?;
            ready.set(true);
            Ok(door)
        }))?;
        rx.recv_timeout(Duration::from_secs(2)).unwrap();
        assert!(matches!(block_on(d.user()), Err(Error::CallbackPanicked)));
        block_on(d.finish())?;
        println!("completed");
        return Ok(());
    }
    if case == "drop" {
        let (tx, rx) = std::sync::mpsc::channel();
        let d = block_on(AsyncDoor::open(move || {
            let owner = thread::current().id();
            let hooks = Hooks {
                before_exit: Some(Box::new(move || {
                    tx.send((owner, thread::current().id())).unwrap()
                })),
                ..Default::default()
            };
            let b = Door::builder().local().silent().hooks(hooks);
            #[cfg(unix)]
            let b = b.host_managed_sighup(true);
            b.init()
        }))?;
        drop(d);
        let (owner, exiting) = rx.recv_timeout(Duration::from_secs(2)).unwrap();
        assert_eq!(owner, exiting);
        println!("completed");
        return Ok(());
    }
    let mut peer = socket::pair(false, "UTF-8", true);
    let ticks = Arc::new(AtomicUsize::new(0));
    let count = ticks.clone();
    let caller = thread::current().id();
    let mut d = block_on(AsyncDoor::open(move || {
        assert_ne!(thread::current().id(), caller);
        let hooks = Hooks {
            kernel: Some(Box::new(move || {
                count.fetch_add(1, Ordering::Relaxed);
            })),
            ..Default::default()
        };
        let b = Door::builder().silent().hooks(hooks);
        #[cfg(unix)]
        let b = b.host_managed_sighup(true);
        b.init()
    }))?;
    let owner = block_on(d.call(|_| Ok(thread::current().id())))?;
    let start = ticks.load(Ordering::Relaxed);
    thread::sleep(Duration::from_millis(180));
    assert!(ticks.load(Ordering::Relaxed) > start);
    match case.as_str() {
        "cancel" => {
            let waker = Waker::from(Arc::new(Notify(thread::current())));
            for ch in ['x', 'y'] {
                {
                    let mut read = pin!(d.read_key());
                    assert!(read
                        .as_mut()
                        .poll(&mut Context::from_waker(&waker))
                        .is_pending());
                    if ch == 'x' {
                        peer.write_all(b"x")?;
                        thread::sleep(Duration::from_millis(80));
                    }
                }
                if ch == 'y' {
                    peer.write_all(b"y")?;
                }
                assert_eq!(block_on(d.read_key())?, Key::Char(ch));
            }
            assert_eq!(
                block_on(d.read_event_timeout(Duration::from_millis(20)))?,
                None
            );
            peer.write_all(b"abc\x08d\r\nz")?;
            assert_eq!(block_on(d.read_line(5))?, "abd");
            assert_eq!(block_on(d.read_key())?, Key::Char('z'));
            assert!(block_on(d.read_event_until(Duration::ZERO))?.is_none());
        }
        "carrier" => {
            drop(peer);
            for _ in 0..100 {
                if let Some(info) = d.exit_info() {
                    assert_eq!(info.reason, opendoors::ExitReason::CarrierLost);
                    break;
                }
                thread::sleep(Duration::from_millis(20));
            }
            let saved = d.exit_info().expect("idle worker missed disconnect");
            // Reading the snapshot must not consume a pending worker error.
            assert!(matches!(block_on(d.finish()), Err(Error::SessionEnded)));
            assert_eq!(opendoors::exit_info(), Some(saved));
            println!("completed");
            return Ok(());
        }
        "lifecycle" => {
            assert_eq!(d.exit_info(), None);
            block_on(d.set_door_time_limit(Duration::from_secs(60), Duration::ZERO))?;
            block_on(d.set_door_time_limit(Duration::ZERO, Duration::ZERO))?;
            block_on(d.set_door_messages(None, None))?;
            block_on(d.set_door_deadline(Duration::from_secs(20), Duration::ZERO))?;
            assert_eq!(
                block_on(d.effective_time())?.source,
                opendoors::TimeSource::Door
            );
            block_on(d.clear_door_deadline())?;
            block_on(d.set_silent(false))?;
            block_on(d.set_silent(true))?;
            block_on(d.println("hello"))?;
            block_on(d.sleep(Duration::from_millis(5)))?;
            assert_eq!(owner, block_on(d.call(|_| Ok(thread::current().id())))?);
            assert!(matches!(
                block_on(d.call::<()>(|_| panic!("test"))),
                Err(Error::CallbackPanicked)
            ));
            block_on(d.poll())?;
            assert!(matches!(
                block_on(AsyncDoor::open(|| Door::builder().init())),
                Err(Error::AlreadyInitialized)
            ));
        }
        _ => unreachable!(),
    }
    block_on(d.finish())?;
    println!("completed");
    Ok(())
}

#[test]
fn async_session() {
    for case in ["cancel", "lifecycle", "drop", "idle_error", "carrier"] {
        let f = Fixture::new(case);
        success(f.command(case).env("BBSDEV_DRP", f.0.join("BBSDEV.DRP")));
    }
}
