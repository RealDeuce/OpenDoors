//! One native session per executable. The same source is an external consumer.
use opendoors_sys::*;
use std::sync::atomic::{AtomicUsize, Ordering};

static EXITS: AtomicUsize = AtomicUsize::new(0);

unsafe extern "C" fn before_exit() {
    EXITS.fetch_add(1, Ordering::Relaxed);
}

#[test]
fn local_session_returns_after_exactly_one_exit_callback() {
    // SAFETY: This executable has exclusive use of OpenDoors. All pointers refer
    // to the loaded library or live buffers, and the callback has static lifetime.
    unsafe {
        let control = od_control_get();
        assert!(!control.is_null());
        assert_eq!(control, std::ptr::addr_of_mut!(od_control));
        (*control).od_force_local = 1;
        (*control).od_disable =
            (DIS_INFOFILE | DIS_NAME_PROMPT | DIS_CARRIERDETECT | DIS_TIMEOUT | DIS_LOCAL_INPUT)
                as WORD;
        (*control).od_silent_mode = 1;
        (*control).od_nocopyright = 1;
        (*control).od_noexit = 1;
        (*control).od_before_exit = Some(before_exit);
        od_init();
        (*control).user_ansi = 1;
        od_set_cursor(3, 2);
        let bytes = b"Hello";
        od_disp(bytes.as_ptr().cast(), bytes.len() as INT, 1);
        od_printf(c"%d".as_ptr(), 42 as INT);
        let (mut row, mut col) = (0, 0);
        od_get_cursor(&mut row, &mut col);
        assert_eq!((row, col), (3, 9));
        od_exit(93, 0);
        assert_eq!(EXITS.load(Ordering::Relaxed), 1);
    }
}
