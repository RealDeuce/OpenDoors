//! Raw OpenDoors 6.4 bindings. See the installed OpenDoor.h for the C contract.
//!
//! Windows static console builds also include ODStat.h functions and
//! szStatusText. They are absent when linking the Windows DLL.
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
// The Windows console personality SDK is linked into static builds.
// The Windows DLL does not export its functions or shared status buffer.
#[cfg(all(windows, not(opendoors_windows_dll)))]
include!("windows_console.rs");

// The header defines these twice on Unix and bindgen keeps the first value.
pub const DIRSEP: u8 = std::path::MAIN_SEPARATOR as u8;
pub const DIRSEP_STR: &[u8; 2] = &[DIRSEP, 0];

use std::sync::atomic::{AtomicBool, Ordering};

static CLAIMED: AtomicBool = AtomicBool::new(false);

/// Run a non-initializing native helper before any session claim. Other
/// callers cannot start or enter another helper until the closure returns.
#[doc(hidden)]
pub fn try_with_preinit<T>(work: impl FnOnce() -> T) -> Option<T> {
    let _release = try_preinit_guard()?;
    Some(work())
}

/// A bounded claim that cannot start a door while it is held.
#[doc(hidden)]
pub struct PreinitGuard(());

impl Drop for PreinitGuard {
    fn drop(&mut self) {
        CLAIMED.store(false, Ordering::Release);
    }
}

/// Reserve pre-session access for a scoped editor.
#[doc(hidden)]
pub fn try_preinit_guard() -> Option<PreinitGuard> {
    try_claim_session().then(|| PreinitGuard(()))
}

/// Claim the single initialization attempt shared by all wrappers in this
/// Cargo dependency graph. The native links key prevents separate versions
/// of this crate from being selected together. Raw C callers and independently
/// loaded plugins must still arrange exclusive ownership with the host.
#[doc(hidden)]
pub fn try_claim_session() -> bool {
    !CLAIMED.swap(true, Ordering::AcqRel)
}

// Pass the actual link decision to opendoors without duplicating SDK or
// feature selection there. No references to private symbols in DLL builds.
#[doc(hidden)]
pub struct ConsoleApi {
    pub add_key: unsafe extern "system" fn(WORD),
    pub remove_key: unsafe extern "system" fn(WORD),
    pub age: unsafe extern "system" fn(*mut std::ffi::c_char),
    pub update: unsafe extern "system" fn(),
    pub display: unsafe extern "system" fn(*const std::ffi::c_char, INT),
    pub read: unsafe extern "system" fn(BYTE, BYTE, BYTE, BYTE, *mut std::ffi::c_void) -> BOOL,
    pub write: unsafe extern "system" fn(BYTE, BYTE, BYTE, BYTE, *mut std::ffi::c_void) -> BOOL,
    pub cursor: unsafe extern "system" fn(BYTE, BYTE),
    pub attribute: unsafe extern "system" fn(BYTE),
    pub status: *mut [std::ffi::c_char; 80],
}

#[doc(hidden)]
#[cfg(all(windows, not(opendoors_windows_dll)))]
pub const CONSOLE_API: Option<ConsoleApi> = Some(ConsoleApi {
    add_key: ODStatAddKey,
    remove_key: ODStatRemoveKey,
    age: ODStatGetUserAge,
    update: ODStatForceStatusUpdate,
    display: ODScrnDisplayBuffer,
    read: ODScrnGetText,
    write: ODScrnPutText,
    cursor: ODScrnSetCursorPos,
    attribute: ODScrnSetAttribute,
    status: std::ptr::addr_of_mut!(szStatusText),
});

#[doc(hidden)]
#[cfg(any(not(windows), opendoors_windows_dll))]
pub const CONSOLE_API: Option<ConsoleApi> = None;
