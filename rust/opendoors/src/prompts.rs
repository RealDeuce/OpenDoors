use crate::{Door, DoorBuilder, Result};

/// Standard activity log entries. Use with [Prompt::Log].
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum LogMessage {
    /// Unexpected loss of carrier.
    CarrierLost,
    /// Operator hangup.
    Hangup,
    /// Session time exhausted.
    TimeExpired,
    /// Session ended for lack of input.
    Inactivity,
    /// Operator return to the BBS.
    ReturnToBbs,
    /// Include `{code}` for the signed exit status.
    ExitCode,
    /// Entry into the operator shell.
    BeforeShell,
    /// Return from the operator shell.
    AfterShell,
    /// Caller page request.
    Paging,
    /// Start of operator chat.
    BeforeChat,
    /// End of operator chat.
    AfterChat,
    /// Include `{name}` for the caller's name.
    Entry,
    /// Include `{reason}` for the requested topic.
    ChatReason,
    /// Session exit message without the exit code.
    Exit,
}

/// A CP437 message or template. Percent signs are always literal.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Prompt {
    /// Message shown when chat ends.
    AfterChat,
    /// Message shown after returning from the operator shell.
    AfterShell,
    /// Message shown before entering chat.
    BeforeChat,
    /// Message shown before opening the operator shell.
    BeforeShell,
    /// Ask the caller for the topic of a page.
    ChatReason,
    /// Ask whether to continue a paginated listing.
    Continue,
    /// Notice sent before hangup.
    HangingUp,
    /// Notice shown when leaving the door.
    Exiting,
    /// First row of operator key help. Allow 80 columns.
    Help,
    /// Second row of operator help. Keep it within 80 columns.
    Help2,
    /// Advance warning that idle time is running out.
    InactivityWarning,
    /// Notice that the inactivity limit was reached.
    InactivityTimeout,
    /// Ten-column indicator for disabled caller input.
    NoKeyboard,
    /// Paging is unavailable at the current time.
    NoSysop,
    /// The operator did not answer before the page expired.
    NoResponse,
    /// Notice that the session time balance is exhausted.
    NoTime,
    /// Indicator for an unavailable file in a listing.
    Offline,
    /// Message displayed while trying to reach the operator.
    Paging,
    /// Request a keystroke before continuing.
    PressKey,
    /// Notice shown while sending RIP graphics.
    SendingRip,
    /// Top status background. Use 80 display columns.
    StatusTop,
    /// Include {name}, {location} and {baud} in that order.
    StatusCaller,
    /// Bottom status background. Use 79 display columns.
    StatusBottom,
    /// Five-column indicator that the sysop has the next session.
    SysopNext,
    /// Include {minutes} or {minutes:4} for a padded value.
    TimeLeft,
    /// Include {minutes}. Maximum 79 bytes after formatting.
    TimeWarning,
    /// Eleven-column indicator that the caller wants to chat.
    WantChat,
    /// Sunday (0) through Saturday (6).
    Day(u8),
    /// January (1) through December (12).
    Month(u8),
    /// Customize the selected activity log entry.
    Log(LogMessage),
}

/// Case-insensitive responses to the listing continuation prompt.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct PageKeys {
    /// Show the next page.
    pub yes: char,
    /// Stop the listing.
    pub no: char,
    /// Continue to the end without further page prompts.
    pub nonstop: char,
}

impl DoorBuilder {
    /// Customize a message before the log opens. The last setting wins.
    pub fn prompt(mut self, prompt: Prompt, text: impl Into<String>) -> Self {
        self.prompts.push((prompt, text.into()));
        self
    }
}

impl Door {
    /// Read a message as Rust text. Suppressed optional messages give None.
    pub fn prompt(&mut self, prompt: Prompt) -> Result<Option<String>> {
        self.session.prompt(prompt)
    }
    /// Replace a live message. Formats use named fields, with doubled braces
    /// for literal braces. Other messages are entirely literal.
    pub fn set_prompt(&mut self, prompt: Prompt, text: &str) -> Result<()> {
        self.session.set_prompt(prompt, Some(text))
    }
    /// Suppress the optional before/after chat and shell messages or the
    /// hangup message. Use [Self::set_prompt] to restore them.
    pub fn suppress_prompt(&mut self, prompt: Prompt) -> Result<()> {
        self.session.set_prompt(prompt, None)
    }
    /// Read the current listing response keys.
    pub fn page_keys(&mut self) -> Result<PageKeys> {
        self.session.page_keys()
    }
    /// Replace all three listing responses together.
    pub fn set_page_keys(&mut self, keys: PageKeys) -> Result<()> {
        self.session.set_page_keys(keys)
    }
}
