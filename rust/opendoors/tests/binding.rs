//! The owned stack used by context managers must enforce the same
//! lifetimes as the closure-based interface.
#![cfg(feature = "binding")]
mod support;
use opendoors::{binding::Session, Door, InputWait, Rect, Result, WindowStyle};

#[test]
fn owned_scopes() {
    let f = support::Fixture::new("binding");
    support::success(&mut f.command("owned"));
}

#[test]
fn abandoned_thread_local_session() {
    let f = support::Fixture::new("abandoned");
    support::success(&mut f.command("abandoned"));
}

#[test]
fn child() -> Result<()> {
    if std::env::var_os("RUST_DOOR_SCENARIO").is_none() {
        return Ok(());
    }
    if std::env::var("RUST_DOOR_SCENARIO").as_deref() == Ok("abandoned") {
        // A binding can allocate its session slot before registering callbacks.
        thread_local! {
            static OWNER: std::cell::RefCell<Option<Session>> = const { std::cell::RefCell::new(None) };
        }
        OWNER.with(|owner| {
            let door = Door::builder()
                .local()
                .silent()
                .registry("registry")
                .init()?;
            owner.replace(Some(Session::new(door)));
            Result::Ok(())
        })?;
        println!("completed");
        return Ok(());
    }
    let mut s = Session::new(
        Door::builder()
            .local()
            .silent()
            .registry("registry")
            .init()?,
    );
    let rect = Rect::new(1, 1, 12, 6);
    let before = s.door().read_cells(rect)?;
    s.window(rect, "Title", WindowStyle::default())?;
    assert_ne!(s.door().read_cells(rect)?, before);
    s.request("test")?;
    assert!(s.request("nested").is_err());
    assert!(s.acquired(InputWait::Poll)?);
    s.pop()?;
    s.pop()?;
    assert_eq!(s.door().read_cells(rect)?, before);
    assert!(s.pop().is_err());
    assert!(s.is_empty());
    s.finish().finish()?;
    println!("completed");
    Ok(())
}

#[cfg(feature = "async")]
#[test]
fn worker_join_waits_for_owner_drop() {
    use opendoors::binding::Worker;
    use std::sync::mpsc;
    struct State(mpsc::Sender<&'static str>);
    impl Drop for State {
        fn drop(&mut self) {
            self.0.send("dropped").unwrap();
        }
    }
    let (tx, rx) = mpsc::channel();
    let worker = Worker::start(move || State(tx), |_| {}).unwrap();
    worker.post(|state| state.0.send("ran").unwrap()).unwrap();
    worker.join().unwrap();
    assert_eq!(rx.try_iter().collect::<Vec<_>>(), ["ran", "dropped"]);
}

#[cfg(feature = "async")]
#[test]
fn last_reference_can_be_released_by_a_worker_job() {
    use opendoors::binding::Worker;
    use std::sync::mpsc;
    let (tx, rx) = mpsc::channel::<Worker<()>>();
    let (done, result) = mpsc::channel();
    let worker = Worker::start(|| (), |_| {}).unwrap();
    worker
        .post(move |_| {
            let worker = rx.recv().unwrap();
            done.send(worker.join()).unwrap();
        })
        .unwrap();
    tx.send(worker).unwrap();
    result
        .recv_timeout(std::time::Duration::from_secs(2))
        .unwrap()
        .unwrap();
}
