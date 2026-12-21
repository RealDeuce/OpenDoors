use crate::{Door, Result};
use std::time::Duration;

/// Persistent caller key supplied or synthesized by the BBS. The bytes
/// can contain legacy text, so equality and hashing preserve them exactly.
#[derive(Clone, Debug, Eq, PartialEq, Hash)]
pub struct UserId(pub(crate) Vec<u8>);

impl UserId {
    pub fn as_bytes(&self) -> &[u8] {
        &self.0
    }
}

/// An owned snapshot. It remains valid across later calls and after shutdown.
#[derive(Clone, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct User {
    pub id: Option<UserId>,
    pub(crate) name_bytes: Vec<u8>,
    pub name: String,
    pub alias: String,
    pub location: String,
    pub security: u16,
}

#[derive(Clone, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct SystemInfo {
    pub name: String,
    pub sysop: String,
    pub node: u16,
}

/// Encoding used on the remote connection. V6 screen cells use CP437.
/// Allow for additional encodings when matching the connection type.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub enum Encoding {
    Cp437,
    Utf8,
}

/// Policy for text that cannot be represented by the selected codec.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub enum EncodingErrors {
    #[default]
    Strict,
    /// Use '?' for outgoing CP437 and U+FFFD for malformed UTF-8 input.
    Replace,
}

/// BBS-reported terminal capabilities. A local window can be smaller.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct Terminal {
    pub columns: u16,
    pub rows: u16,
    pub ansi: bool,
    pub rip: bool,
    pub encoding: Encoding,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub enum TimeRemaining {
    /// Session time with whole-minute precision. Expired balances are zero.
    Finite(Duration),
    /// The V6 counter is saturated. The BBS may have no deadline or a distant one.
    AtMaximum,
}

/// Whole-second inactivity limit and advance warning. A zero warning is silent.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Inactivity {
    pub timeout: Duration,
    pub warning: Duration,
}

impl Inactivity {
    pub const DISABLED: Self = Self::new(Duration::ZERO, Duration::ZERO);

    /// The warning must fit inside the timeout. Validation occurs when applied.
    pub const fn new(timeout: Duration, warning: Duration) -> Self {
        Self { timeout, warning }
    }
}

impl Door {
    pub fn user(&mut self) -> Result<User> {
        self.session.user()
    }
    pub fn system(&mut self) -> Result<SystemInfo> {
        self.session.system()
    }
    pub fn terminal(&mut self) -> Result<Terminal> {
        self.session.terminal()
    }
    pub fn time_remaining(&mut self) -> Result<TimeRemaining> {
        self.session.time_remaining()
    }

    /// Replace the active balance in whole minutes. V6 can add back minutes
    /// withheld at startup and write the adjusted balance to legacy records.
    pub fn set_time_remaining(&mut self, remaining: Duration) -> Result<()> {
        self.session.set_time_remaining(remaining)
    }
    pub fn inactivity(&mut self) -> Result<Inactivity> {
        self.session.inactivity()
    }
    pub fn set_inactivity(&mut self, policy: Inactivity) -> Result<()> {
        self.session.set_inactivity(policy)
    }
}

impl User {
    /// Original name bytes for exact matching in legacy records such as Vote.
    /// Prefer [Self::id] as the key for new application data.
    pub fn name_bytes(&self) -> &[u8] {
        &self.name_bytes
    }
}
impl Encoding {
    /// Strictly encode a data record without adding terminators or framing.
    pub fn encode(self, text: &str) -> Result<Vec<u8>> {
        match self {
            Self::Cp437 => crate::backend::encode(text, EncodingErrors::Strict),
            Self::Utf8 => Ok(text.as_bytes().to_vec()),
        }
    }
    /// Decode a complete data record, preserving embedded control characters.
    pub fn decode(self, bytes: &[u8]) -> Result<String> {
        match self {
            Self::Cp437 => Ok(bytes
                .iter()
                .copied()
                .map(crate::backend::character)
                .collect()),
            Self::Utf8 => std::str::from_utf8(bytes)
                .map(str::to_owned)
                .map_err(|_| crate::Error::Encoding),
        }
    }
}
