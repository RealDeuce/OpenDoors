use std::{fmt, io};

/// An operation returns `Ok(value)` on success or `Err(error)` with an [Error].
/// Use `?` to propagate the error while keeping the successful value.
pub type Result<T> = std::result::Result<T, Error>;

/// Failures that the wrapper or native toolkit can positively identify.
#[derive(Debug)]
#[non_exhaustive]
pub enum Error {
    /// Drop-file discovery or parsing failed before session startup.
    DropFile {
        /// Machine-readable failure category.
        kind: crate::DropIssue,
        /// Field or operation that failed.
        detail: &'static str,
        /// Selected candidate or original request.
        path: std::path::PathBuf,
        /// Runtime errno, when available.
        source: Option<io::Error>,
    },
    /// The portable argument parser encountered a help flag. Display [crate::USAGE].
    HelpRequested,
    /// The process has already attempted to initialize OpenDoors.
    AlreadyInitialized,
    /// A Rust callback panicked and the binding caught it at the native boundary.
    CallbackPanicked,
    /// OpenDoors has ended the session. Stop using session operations.
    SessionEnded,
    /// The remote connection was lost.
    Disconnected,
    /// Reserved for backends that can identify the cause of shutdown.
    /// V6 reports [Self::SessionEnded] even when the clock expires.
    TimeExpired,
    /// The operation requires screen capabilities the terminal lacks.
    NoAnsi,
    /// The selected display file contained no matching section.
    SectionNotFound,
    /// A complete response was too long, unrepresentable or outside the requested range.
    InvalidInput,
    /// The operation exceeded its wait limit.
    Timeout,
    /// Native initialization failed before a usable session was established.
    Initialization,
    /// The named input failed validation.
    InvalidParameter(&'static str),
    /// Input is malformed or a character cannot be represented with the selected codec.
    Encoding,
    /// The named operation is unavailable on this platform, build or transport.
    Unsupported(&'static str),
    /// An operation failed with a native diagnostic.
    Native {
        /// Name of the operation that failed.
        operation: &'static str,
        /// Native diagnostic number reported by the library.
        code: i32,
    },
    /// An independent lock request failed at the operating system boundary.
    FileLock {
        /// Failed operation.
        operation: &'static str,
        /// Path supplied to the request.
        path: std::path::PathBuf,
        /// Original OS error.
        source: io::Error,
    },
    /// An underlying I/O operation failed. Inspect the wrapped error for details.
    Io(io::Error),
    /// The application and the following release or shutdown both failed.
    Cleanup {
        /// Original failure from the application or operation.
        application: Box<Error>,
        /// Additional error while releasing a resource or ending the session.
        cleanup: Box<Error>,
    },
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::DropFile {
                kind,
                detail,
                path,
                source,
            } => {
                write!(f, "drop file {kind:?} {}: {detail}", path.display())?;
                if let Some(error) = source {
                    write!(f, " ({error})")?;
                }
                Ok(())
            }
            Self::HelpRequested => f.write_str(crate::USAGE),
            Self::CallbackPanicked => f.write_str("an application callback panicked"),
            Self::AlreadyInitialized => f.write_str("OpenDoors initialization already attempted"),
            Self::SessionEnded => f.write_str("the door session has ended"),
            Self::Disconnected => f.write_str("connection lost"),
            Self::TimeExpired => f.write_str("session time expired"),
            Self::SectionNotFound => f.write_str("display section not found"),
            Self::NoAnsi => f.write_str("terminal lacks the required screen capabilities"),
            Self::InvalidInput => f.write_str("invalid prompt response"),
            Self::Timeout => f.write_str("operation timed out"),
            Self::Initialization => f.write_str("OpenDoors initialization failed"),
            Self::InvalidParameter(name) => write!(f, "invalid {name}"),
            Self::Encoding => f.write_str("invalid or unrepresentable text"),
            Self::Unsupported(feature) => write!(f, "unsupported operation: {feature}"),
            Self::Native { operation, code } => {
                write!(f, "{operation} failed with OpenDoors error {code}")
            }
            Self::FileLock {
                operation,
                path,
                source,
            } => write!(f, "{operation} {}: {source}", path.display()),
            Self::Io(source) => source.fmt(f),
            Self::Cleanup {
                application,
                cleanup,
            } => write!(f, "{application} (cleanup also failed: {cleanup})"),
        }
    }
}

impl std::error::Error for Error {
    fn source(&self) -> Option<&(dyn std::error::Error + 'static)> {
        match self {
            Self::DropFile {
                source: Some(error),
                ..
            }
            | Self::Io(error)
            | Self::FileLock { source: error, .. } => Some(error),
            Self::Cleanup { application, .. } => Some(application.as_ref()),
            _ => None,
        }
    }
}

impl From<io::Error> for Error {
    fn from(source: io::Error) -> Self {
        Self::Io(source)
    }
}
