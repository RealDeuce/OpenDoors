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
fn child() -> Result<()> {
    if std::env::var_os("RUST_DOOR_SCENARIO").is_none() {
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
