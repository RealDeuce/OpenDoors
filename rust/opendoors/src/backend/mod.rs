mod v6;
#[cfg(unix)]
pub(crate) use v6::notify_hangup;
#[cfg(feature = "binding")]
pub(crate) use v6::WindowHandle;
pub(crate) use v6::{
    character, cp437_byte, edit_multiline, encode, exit_info, fit_text, is_stream_socket,
    split_before_init, with_window, writeback_error, writeback_info, BitmapHandle, ChatFlag,
    Console, Editor, FileTicket, Grid, LocalSnapshot, SavedCaller, Session, Snapshot, Wait,
    HEADER_VERSION,
};
