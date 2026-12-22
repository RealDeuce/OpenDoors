//! Public behavior shared by the workspace and an out-of-tree application.
//! Keep this file independent of the selected backend.
use opendoors::{Connection, Door, Error, Result};
use std::time::Duration;

#[test]
fn local_door_contract() -> Result<()> {
    let mut door = Door::builder()
        .program("Consumer", "1")
        .local()
        .silent()
        .init()?;
    assert_eq!(door.connection()?, Connection::Local);
    let user = door.user()?;
    let original = user.name.clone();
    let terminal = door.terminal()?;
    assert!(terminal.columns > 10 && terminal.rows > 3);
    door.clear_screen()?;
    door.set_cursor(1, 2)?;
    door.print(format_args!("{}% `é`", 7))?;
    assert_eq!(door.cursor()?, (1, 8));
    assert_eq!(door.cell(1, 6)?.character, 'é');
    assert!(door.screen_snapshot_size()? > 0);
    let saved = door.save_screen()?;
    door.clear_screen()?;
    door.restore_screen(&saved)?;
    assert_eq!(door.cell(1, 6)?.character, 'é');
    assert_eq!(door.read_event_timeout(Duration::from_millis(5))?, None);
    door.poll()?;
    door.finish()?;
    assert_eq!(user.name, original);
    assert!(matches!(
        Door::builder().local().init(),
        Err(Error::AlreadyInitialized)
    ));
    Ok(())
}
