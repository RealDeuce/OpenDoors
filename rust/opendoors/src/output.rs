use crate::{Door, DoorBuilder, Error, Result};
use std::{fmt, path::Path, time::Duration};

/// Logical line counter retained between CP437 chunks.
#[derive(Default, Clone, Copy, Debug)]
pub struct Pager {
    /// Page height, or zero for nonstop.
    pub rows: u16,
    /// Rows occupied by a header or preceding output.
    pub lines: u16,
    /// Preserve this flag across chunks for split CRLF.
    pub after_cr: bool,
}

impl Door {
    /// Flush a trailing carriage return once without prompting.
    pub fn finish_page(&mut self, page: &mut Pager) -> Result<()> {
        self.session.finish_page(page)
    }

    /// Display through the next boundary. Zero consumed from nonempty input
    /// means the page is full. Reset lines before resuming, set rows to zero
    /// for nonstop or discard the remainder to abort. Call [Self::finish_page] at EOF.
    pub fn page_chunk(&mut self, page: &mut Pager, bytes: &[u8]) -> Result<usize> {
        self.session.page_chunk(page, bytes)
    }
}

/// Keywords in native color descriptions, including synonyms and modifiers.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum ColorWord {
    /// Keyword for black.
    Black,
    /// Keyword for blue.
    Blue,
    /// Keyword for green.
    Green,
    /// Keyword for cyan.
    Cyan,
    /// Keyword for red.
    Red,
    /// Keyword for magenta.
    Magenta,
    /// Keyword for yellow.
    Yellow,
    /// Keyword for white.
    White,
    /// Keyword for brown.
    Brown,
    /// Keyword for grey.
    Grey,
    /// Modifier for high-intensity foreground text.
    Bright,
    /// Modifier for blinking text on compatible terminals.
    Flashing,
}

/// Markers used only by color-aware formatted output. Each marker must
/// encode as one nonzero CP437 byte. A missing marker disables that form.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct ColorMarkup {
    /// Surround a color description. Takes priority if both markers match.
    pub delimiter: Option<char>,
    /// Introduce a single attribute byte.
    pub attribute_prefix: Option<char>,
}

impl ColorMarkup {
    /// Treat both marker forms as ordinary text.
    pub const DISABLED: Self = Self {
        delimiter: None,
        attribute_prefix: None,
    };
}

impl Default for ColorMarkup {
    fn default() -> Self {
        Self {
            delimiter: Some('`'),
            attribute_prefix: None,
        }
    }
}

/// IBM-PC attributes used by [Door::list_files].
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct ListingColors {
    /// Attribute for the listing heading.
    pub title: u8,
    /// Attribute for each filename.
    pub name: u8,
    /// Attribute for the file size.
    pub size: u8,
    /// Attribute for the offline file indicator.
    pub offline: u8,
    /// Attribute for the file description.
    pub comment: u8,
}

/// File display and terminal emulation policy. Start with [Door::file_display]
/// to preserve the caller's page preference and configured colors.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct FileDisplay {
    /// Prompt for continuation at page boundaries.
    pub page_pausing: bool,
    /// Let the caller pause and resume file output.
    pub allow_pause: bool,
    /// Let the caller interrupt the display before the end.
    pub allow_stop: bool,
    /// Interpret RemoteAccess and QuickBBS substitutions in trusted output.
    pub remote_access_codes: bool,
    /// Pace emulated output to simulate the modem rate.
    pub simulate_modem: bool,
    /// IBM text attributes used for FILES.BBS listings.
    pub colors: ListingColors,
}

impl DoorBuilder {
    /// Replace one color keyword before setup. ASCII letters are uppercased.
    /// An empty name restores the default. Maximum 32 CP437 bytes.
    pub fn color_name(mut self, word: ColorWord, name: impl Into<String>) -> Self {
        self.color_names[word as usize] = Some(name.into());
        self
    }
}

impl Door {
    /// Current logical attribute, or None before V6 knows the attribute.
    pub fn attribute(&mut self) -> Result<Option<u8>> {
        self.session.attribute()
    }

    /// Read one configured color keyword.
    pub fn color_name(&mut self, word: ColorWord) -> Result<String> {
        self.session.color_name(word)
    }

    /// Interpret a color description using the current keyword table.
    /// Unrecognized words are ignored. The starting attribute is 0x07.
    pub fn parse_color(&mut self, description: &str) -> Result<u8> {
        self.session.parse_color(description)
    }

    /// Read the current color markup markers.
    pub fn color_markup(&mut self) -> Result<ColorMarkup> {
        self.session.color_markup()
    }

    /// Set both markers after checking that each fits one nonzero CP437 byte.
    pub fn set_color_markup(&mut self, markup: ColorMarkup) -> Result<()> {
        self.session.set_color_markup(markup)
    }

    /// Format trusted text with inline color changes. Percent signs stay
    /// literal. Use [Self::print] for text that may contain user input.
    pub fn print_colored(&mut self, text: impl fmt::Display) -> Result<()> {
        self.session.print_colored(&text.to_string())
    }

    /// Display CP437 bytes with inline color markup. Use this to supply
    /// binary attributes after a configured prefix. NUL is invalid.
    pub fn write_colored(&mut self, bytes: &[u8]) -> Result<()> {
        self.session.write_colored(bytes)
    }

    /// Read the current listing, pausing and emulation options.
    pub fn file_display(&mut self) -> Result<FileDisplay> {
        self.session.file_display()
    }

    /// Update file display, listing and terminal emulation options.
    pub fn set_file_display(&mut self, display: FileDisplay) -> Result<()> {
        self.session.set_file_display(display)
    }

    /// Display a section starting at a case-sensitive `@#` marker.
    /// The section is a prefix of up to 253 CP437 bytes without the marker.
    pub fn send_file_section(&mut self, path: impl AsRef<Path>, section: &str) -> Result<()> {
        self.session.send_file_section(path.as_ref(), section)
    }

    /// Display a FILES.BBS index, a directory containing one, or a named
    /// compatible index. An empty path uses the current directory.
    pub fn list_files(&mut self, path: impl AsRef<Path>) -> Result<()> {
        self.session.list_files(path.as_ref())
    }
}

/// Which displays receive output. Each operation lists supported destinations.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub enum Destination {
    /// Send output to the operator display only.
    Local,
    /// Send output to the remote caller only.
    Remote,
    /// Send output to both local and remote displays.
    Both,
}

/// Progress in original input bytes, even when Telnet expands a byte on the wire.
pub struct SendError<'a> {
    /// Number of input bytes accepted before the failure.
    pub accepted: usize,
    /// Remaining slice of the original input. Retry only this suffix when appropriate.
    pub unsent: &'a [u8],
    /// Reason the send stopped.
    pub error: Error,
}

impl fmt::Display for SendError<'_> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(
            f,
            "{} after {} bytes ({} remaining)",
            self.error,
            self.accepted,
            self.unsent.len()
        )
    }
}

impl fmt::Debug for SendError<'_> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        fmt::Display::fmt(self, f)
    }
}
impl std::error::Error for SendError<'_> {
    fn source(&self) -> Option<&(dyn std::error::Error + 'static)> {
        Some(&self.error)
    }
}

impl Door {
    /// Whether text attributes can be changed for this caller.
    pub fn supports_color(&mut self) -> Result<bool> {
        self.session.supports_color()
    }
    /// Whether cursor positioning is available.
    pub fn supports_cursor(&mut self) -> Result<bool> {
        self.session.supports_cursor()
    }
    /// Display literal runs, restoring the previous PC attribute once.
    pub fn print_batch(&mut self, runs: &[(&str, u8)]) -> Result<()> {
        self.session.print_batch(runs)
    }

    /// Display literal text in a temporary PC attribute when supported.
    pub fn print_literal(&mut self, text: impl fmt::Display, attribute: u8) -> Result<()> {
        self.session.print_literal(&text.to_string(), attribute)
    }
    /// Format first, then display literal text on both screens. Percent signs
    /// and backticks are ordinary characters. Control characters are retained.
    /// V6 uses CP437 cells, including with UTF-8 transport. By default a
    /// character outside CP437 rejects the entire write.
    pub fn print(&mut self, text: impl fmt::Display) -> Result<()> {
        self.session.print(&text.to_string())
    }
    /// As [Self::print], followed by CR LF in the same block.
    pub fn println(&mut self, text: impl fmt::Display) -> Result<()> {
        self.session.print(&format!("{text}\r\n"))
    }
    /// Display a character up to 255 times in the current attribute.
    /// Uses the AVATAR repeat command when available. Prefer printable
    /// characters because terminals differ in their handling of controls.
    pub fn repeat(&mut self, character: char, count: u8) -> Result<()> {
        self.session.repeat(character, count)
    }
    /// Counted CP437 display, including NUL. Supports Both or Remote.
    /// Native display operations cannot confirm delivery. For progress
    /// reporting, use [Self::write_raw].
    pub fn write_encoded(&mut self, bytes: &[u8], to: Destination) -> Result<()> {
        self.session.display(bytes, to)
    }
    /// Interpret an ANSI, AVATAR or BBS display stream. Supports Local or
    /// Both. Embedded NUL is rejected. Local-only changes do not affect a
    /// remote session's virtual screen. Commands can pause for input.
    pub fn write_emulated(&mut self, bytes: &[u8], to: Destination) -> Result<()> {
        self.session.emulate(bytes, to)
    }
    /// Send bytes directly to Remote, with one retry budget for the block.
    /// None allows indefinite retries. Zero makes an immediate attempt.
    /// On timeout resume with exactly [SendError::unsent]. Keep CR LF together
    /// in Telnet NVT mode. Telnet always doubles IAC. Success means acceptance
    /// by the transport. It does not confirm delivery.
    pub fn write_raw<'a>(
        &mut self,
        bytes: &'a [u8],
        to: Destination,
        timeout: Option<Duration>,
    ) -> std::result::Result<(), SendError<'a>> {
        self.session.send(bytes, to, timeout)
    }
    /// Display a trusted BBS file. Omit the extension for native selection
    /// according to the caller's RIP, AVATAR, ANSI or plain text capabilities.
    pub fn send_file(&mut self, path: impl AsRef<Path>) -> Result<()> {
        self.session.send_file(path.as_ref())
    }
}
