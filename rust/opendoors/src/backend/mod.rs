mod v6;
#[cfg(feature = "binding")]
pub(crate) use v6::WindowHandle;
pub(crate) use v6::{
    character, cp437_byte, edit_multiline, encode, split_before_init, with_window, BitmapHandle,
    ChatFlag, Console, LocalSnapshot, Session, Snapshot, Wait, HEADER_VERSION,
};
