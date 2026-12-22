#[path = "support/socket.rs"]
mod socket;
mod support;

use opendoors::{BitmapEvent, BitmapMode, Door, Error, InputWait, Result};
use std::io::Write;
use std::time::Duration;
use support::{success, Fixture};

#[test]
fn bitmap_lifetime() {
    let f = Fixture::new("bitmap");
    success(&mut f.command("off"));
    // An installed SDK with an operator display can also run this test
    // against a real backend on a private X server or a Windows desktop.
    if let Ok(display) = std::env::var("OPENDOORS_TEST_BITMAP") {
        success(f.command("window").env("OPENDOORS_LOCAL_DISPLAY", display));
    }
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let mut peer = socket::pair(true, "IBM437", true);
    let mut door = Door::builder().drop_file("door32.sys").init()?;
    let mode = BitmapMode::new(3, 2, 2).aspect(4, 3);
    for invalid in [
        BitmapMode::new(0, 3, 2),
        mode.aspect(0, 1),
        BitmapMode::new(1, 1, 0),
        BitmapMode::new(2, 2, 257),
    ] {
        assert!(matches!(
            door.open_bitmap(invalid),
            Err(Error::InvalidParameter(_))
        ));
    }
    if case == "off" {
        assert!(matches!(door.open_bitmap(mode), Err(Error::Unsupported(_))));
    } else {
        let colors = [[0, 0, 0], [240, 0, 60]];
        let pixels = [0, 1, 1, 255, 1, 1, 0];
        {
            let mut bitmap = door.open_bitmap(mode)?;
            assert!(bitmap.present(&pixels, 2, &colors).is_err());
            assert!(bitmap.present(&pixels[..6], 4, &colors).is_err());
            assert!(bitmap.present(&pixels, 4, &colors[..1]).is_err());
            assert!(bitmap.present(&pixels, 3, &colors).is_err());
            bitmap.present(&pixels, 4, &colors)?;
            for visible in [false, true] {
                bitmap.set_pointer_visible(visible)?;
            }
            assert!(bitmap.wait(InputWait::Until(Duration::ZERO))?.is_none());
            assert!(bitmap.wait(InputWait::Timeout(Duration::MAX)).is_err());
            assert!(!matches!(
                bitmap.wait(InputWait::Poll)?,
                Some(BitmapEvent::Close)
            ));
            let _ = bitmap.wait(InputWait::Timeout(Duration::from_millis(2)))?;
            peer.write_all(b"R")?;
            assert_eq!(bitmap.door().read_key_byte()?, b'R');
            assert!(bitmap.door().open_bitmap(mode).is_err());
        }
        let unwind = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
            let _bitmap = door.open_bitmap(mode).unwrap();
            panic!("intentional unwind")
        }));
        assert!(unwind.is_err());
        door.open_bitmap(mode)?.close();
    }
    door.finish()?;
    println!("completed {case}");
    Ok(())
}
