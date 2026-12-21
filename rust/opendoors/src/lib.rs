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
#![deny(unsafe_code)]

#[allow(unsafe_code)]
mod backend;
mod builder;
mod caller;
mod error;
mod input;
mod output;
mod screen;
mod services;
mod transport;

pub use builder::{DoorBuilder, USAGE};
pub use caller::{
    Encoding, EncodingErrors, Inactivity, SystemInfo, Terminal, TimeRemaining, User, UserId,
};
pub use error::{Error, Result};
pub use input::{Connection, InputEvent, InputSource, Key};
pub use output::{Destination, SendError};
pub use screen::{Cell, Color, Rect, SavedScreen};
pub use services::Notification;
pub use transport::{SuppressedDoor, TelnetBinary, TelnetStatus};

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
