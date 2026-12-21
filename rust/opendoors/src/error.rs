use std::{fmt, io};

/// Result of an OpenDoors operation.
pub type Result<T> = std::result::Result<T, Error>;

/// Failures that the wrapper or native toolkit can positively identify.
#[derive(Debug)]
#[non_exhaustive]
pub enum Error {
    HelpRequested,
    AlreadyInitialized,
    SessionEnded,
    Disconnected,
    /// Reserved for backends that can identify the cause of shutdown.
    /// V6 reports [Self::SessionEnded] even when the clock expires.
    TimeExpired,
    NoAnsi,
    Timeout,
    Initialization,
    InvalidParameter(&'static str),
    Encoding,
    Unsupported(&'static str),
    Native {
        operation: &'static str,
        code: i32,
    },
    Io(io::Error),
    /// The application and the following release or shutdown both failed.
    Cleanup {
        application: Box<Error>,
        cleanup: Box<Error>,
    },
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::HelpRequested => f.write_str(crate::USAGE),
            Self::AlreadyInitialized => f.write_str("OpenDoors initialization already attempted"),
            Self::SessionEnded => f.write_str("the door session has ended"),
            Self::Disconnected => f.write_str("connection lost"),
            Self::TimeExpired => f.write_str("session time expired"),
            Self::NoAnsi => f.write_str("terminal lacks the required screen capabilities"),
            Self::Timeout => f.write_str("operation timed out"),
            Self::Initialization => f.write_str("OpenDoors initialization failed"),
            Self::InvalidParameter(name) => write!(f, "invalid {name}"),
            Self::Encoding => f.write_str("invalid or unrepresentable text"),
            Self::Unsupported(feature) => write!(f, "unsupported operation: {feature}"),
            Self::Native { operation, code } => {
                write!(f, "{operation} failed with OpenDoors error {code}")
            }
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
            Self::Io(error) => Some(error),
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
