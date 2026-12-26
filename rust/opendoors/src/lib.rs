//! Write a BBS door using a single, explicitly initialized OpenDoors session.
//!
//! OpenDoors owns process-global state. Use one Rust application as the sole
//! owner. Do not operate the same library from another plugin or raw C code.
//! Some fatal V6 initialization paths terminate the process directly. Use a
//! separate process when the host must survive all native failures.
//!
//! ```no_run
//! use opendoors::{Door, Error, Result, USAGE};
//!
//! fn main() -> Result<()> {
//!     let builder = Door::builder().program("Hello", "1");
//!     let builder = match builder.parse_args() {
//!         Err(Error::HelpRequested) => {
//!             println!("Hello {USAGE}");
//!             return Ok(());
//!         }
//!         result => result?,
//!     };
//!     builder.run(|door| {
//!         let user = door.user()?;
//!         door.println(format_args!("Hello, {}!", user.name))?;
//!         door.read_key()?;
//!         Ok(())
//!     })
//! }
//! ```
#![deny(unsafe_code, missing_docs)]

#[cfg(feature = "async")]
mod async_door;
#[allow(unsafe_code)]
mod backend;
#[cfg(feature = "binding")]
pub mod binding;
#[cfg(feature = "async")]
pub use async_door::AsyncDoor;
mod bitmap;
mod builder;
mod caller;
mod canvas;
pub use canvas::{Canvas, CanvasCapabilities, CanvasMode, Glyph};
mod communications;
pub use communications::{CommMethod, Communications, FifoTrigger, FlowControl, SerialOptions};
mod configuration;
pub use configuration::{ConfigFile, ConfigKeyword, CustomLine};
mod console;
mod editor;
mod error;
mod hooks;
mod input;
mod metadata;
pub use metadata::{
    LaunchSettings, LegacySettings, ProgramInfo, WindowIcon, WindowOptions, WindowShow,
};
mod native_args;
mod output;
mod policy;
mod popup;
mod process;
mod prompts;
pub use prompts::{LogMessage, PageKeys, Prompt};
mod screen;
mod services;
mod transport;

pub use bitmap::{Bitmap, BitmapEvent, BitmapMode, MouseAction, MouseButtons};
pub use builder::{DoorBuilder, GraphicsMode, LaunchOverrides, USAGE};
pub use caller::{
    DropFields, DropFileFormat, DropFileInfo, DropIssue, DropOptions, DropRecord, DropSource,
    DropTransport, Encoding, EncodingErrors, EventStatus, Geometry, Inactivity, LaunchInfo,
    LineSettings, Secret, SizeSource, SystemInfo, Terminal, TimeRemaining, User, UserId,
};
pub use console::{Personality, PersonalityContext, PersonalityEvent};
pub use editor::{
    EditAction, EditedField, EditedText, EditorInput, FieldOptions, MenuAction, MultilineOptions,
    TextFormat,
};
pub use error::{Error, Result};
pub use hooks::{
    ChatControl, ChatDecision, CustomLogin, FrameHook, Hook, Hooks, MissingFile, OperatorKey,
    OperatorKeys, TimeMessageHook,
};
pub use input::{
    ByteEvent, ByteKey, ChoicePage, Connection, InputEvent, InputMode, InputSource, InputWait, Key,
    ReadOptions, TimedInput,
};
pub use output::{
    ColorMarkup, ColorWord, Destination, FileDisplay, ListingColors, Pager, SendError,
};
pub use policy::{
    exit_info, writeback_error, writeback_info, EofPolicy, ExitInfo, ExitLevels, ExitPolicy,
    ExitReason, Feature, Graphics, PagePolicy, Paging, SessionPolicy, Shutdown, StatusLine,
    TimeBudget, TimeSource, WritebackInfo, WritebackIssue,
};
pub use popup::{Border, DisplayStyle, Popup, PopupMenu, PopupResult};
pub use process::Program;
pub use screen::{Cell, Color, LocalScreen, Rect, SavedScreen, ScrollMode, WindowStyle};
pub use services::{
    FileLock, LocalTerminal, LockMode, LockStrategy, MenuResult, MenuWait, Notification,
    Reservation, ReservationStatus,
};
pub use transport::{SuppressedDoor, TelnetBinary, TelnetStatus};

/// Major, minor and patch of the OpenDoors header used by this binding.
/// This compile-time value does not query the library loaded at runtime.
pub const HEADER_VERSION: (u8, u8, u8) = backend::HEADER_VERSION;

/// Cumulative OpenDoors interface revision, independent of the release version.
pub const API_REVISION: u32 = opendoors_sys::OD_API_REVISION;

/// Exclusive ownership of the process's single OpenDoors session.
///
/// A door stays on one application thread. Shutdown consumes it.
/// Dropping an active door attempts cleanup without reporting errors.
///
/// ```compile_fail
/// fn move_to_worker(door: opendoors::Door) {
///     std::thread::spawn(move || door.finish());
/// }
/// ```
///
/// ```compile_fail
/// fn share<T: Sync>() {}
/// share::<opendoors::Door>();
/// ```
///
/// ```compile_fail
/// fn close_twice(door: opendoors::Door) {
///     door.finish().unwrap();
///     door.hangup().unwrap();
/// }
/// ```
pub struct Door {
    session: backend::Session,
}

impl Door {
    /// Configure a door without entering the native library.
    pub fn builder() -> DoorBuilder {
        DoorBuilder::default()
    }

    /// Read [crate::writeback_info] after explicit or automatic shutdown.
    pub fn writeback_info(&self) -> Option<crate::WritebackInfo> {
        crate::writeback_info()
    }

    /// Read the [crate::writeback_error] after explicit or automatic shutdown.
    pub fn writeback_error(&self) -> Option<i32> {
        crate::writeback_error()
    }

    /// Read the saved [exit_info] even after [Error::SessionEnded].
    pub fn exit_info(&self) -> Option<ExitInfo> {
        exit_info()
    }

    /// Change silent mode for subsequent local activity. This does not
    /// create a display or repeat startup prompts.
    pub fn set_silent(&mut self, silent: bool) -> Result<()> {
        self.session.set_silent(silent)
    }

    /// Service the cooperative kernel during computation between I/O calls.
    /// Returns [Error::SessionEnded] if OpenDoors initiated shutdown.
    pub fn poll(&mut self) -> Result<()> {
        self.session.poll()
    }

    /// Return to the BBS, keeping the caller connected.
    pub fn finish(mut self) -> Result<()> {
        self.session.close(false)
    }

    /// Request a hangup during shutdown.
    pub fn hangup(mut self) -> Result<()> {
        self.session.close(true)
    }
}
