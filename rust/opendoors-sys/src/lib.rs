//! Raw OpenDoors 6.4 bindings. See the installed OpenDoor.h for the C contract.
//!
//! The caller must serialize all access, including globals, callbacks and
//! pointers returned by the library. Do not combine independent native users
//! in a process. Windows control fields may be unaligned. Prefer the safe
//! opendoors crate when writing doors.
#![allow(non_snake_case, non_camel_case_types, non_upper_case_globals)]

#[cfg(unix)]
include!("unix.rs");
#[cfg(windows)]
include!("windows.rs");

// The header defines these twice on Unix and bindgen keeps the first value.
pub const DIRSEP: u8 = std::path::MAIN_SEPARATOR as u8;
pub const DIRSEP_STR: &[u8; 2] = &[DIRSEP, 0];

/// Claim the single initialization attempt shared by all wrappers in this
/// Cargo dependency graph. The native links key prevents separate versions
/// of this crate from being selected together. Raw C callers and independently
/// loaded plugins must still arrange exclusive ownership with the host.
#[doc(hidden)]
pub fn try_claim_session() -> bool {
    use std::sync::atomic::{AtomicBool, Ordering};

    static CLAIMED: AtomicBool = AtomicBool::new(false);
    !CLAIMED.swap(true, Ordering::AcqRel)
}
