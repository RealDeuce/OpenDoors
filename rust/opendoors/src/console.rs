use crate::{backend, Cell, Door, DoorBuilder, OperatorKey, Rect, Result, StatusLine};
use std::{fmt, ops::RangeInclusive, rc::Rc};

/// V6 console personalities. Registered names are case insensitive.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Personality {
    /// Standard OpenDoors operator display.
    Standard,
    /// Compact single-row OpenDoors display.
    OneRow,
    /// RemoteAccess-style display and operator commands.
    RemoteAccess,
    /// Wildcat-style display and operator commands.
    Wildcat,
    /// PCBoard-style display and operator commands.
    PcBoard,
    /// Select a registered personality by its case-insensitive name.
    Named(String),
}

impl From<&str> for Personality {
    fn from(name: &str) -> Self {
        Self::Named(name.into())
    }
}

/// Operation requested of an application personality.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PersonalityEvent {
    /// Prepare the personality for use.
    Initialize,
    /// Draw the requested status display.
    Display(StatusLine),
    /// Refresh a previously drawn status display.
    Update(StatusLine),
    /// Handle an operator keystroke.
    Hotkey(OperatorKey),
    /// Release personality state when it is deselected.
    Deinitialize,
}

type Callback = dyn Fn(PersonalityEvent, &mut PersonalityContext) -> Result<()>;
pub(crate) struct Definition {
    pub name: String,
    pub rows: RangeInclusive<u8>,
    pub handler: Rc<Callback>,
}

impl fmt::Debug for Definition {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("Personality")
            .field("name", &self.name)
            .field("rows", &self.rows)
            .finish_non_exhaustive()
    }
}

impl DoorBuilder {
    /// Enable configured personality selection on Windows consoles.
    pub fn multiple_personalities(mut self, enabled: bool) -> Self {
        self.mps = enabled;
        self
    }
    /// Startup fallback when no configuration selection succeeds.
    pub fn default_personality(mut self, personality: Personality) -> Self {
        self.personality = Some(personality);
        self
    }
    /// Register a named callback before initialization. Supply the inclusive
    /// zero-based rows reserved for ordinary application output.
    pub fn add_personality(
        mut self,
        name: impl Into<String>,
        output_rows: RangeInclusive<u8>,
        handler: impl Fn(PersonalityEvent, &mut PersonalityContext) -> Result<()> + 'static,
    ) -> Self {
        self.personalities.push(Definition {
            name: name.into(),
            rows: output_rows,
            handler: Rc::new(handler),
        });
        self
    }
}

impl Door {
    /// Select a built-in personality or a registered name.
    pub fn set_personality(&mut self, personality: impl Into<Personality>) -> Result<()> {
        self.session.set_personality(personality.into())
    }
    /// Select a display or hide the status area on a classic Windows console.
    pub fn set_status_line(&mut self, line: StatusLine) -> Result<()> {
        self.session.set_status_line(line)
    }
    /// The last status selection recorded by V6.
    pub fn status_line(&mut self) -> Result<StatusLine> {
        self.session.status_line()
    }
    /// Request a complete redraw on the next kernel pass.
    pub fn request_status_redraw(&mut self) -> Result<()> {
        self.session.request_status_redraw()
    }
    /// Whether the complete redraw request remains pending.
    pub fn status_redraw_pending(&mut self) -> Result<bool> {
        self.session.status_redraw_pending()
    }
    /// Request an incremental update and service the kernel immediately.
    pub fn force_status_update(&mut self) -> Result<()> {
        self.session.force_status_update()
    }
}

/// Exclusive access during a personality callback. The screen is available
/// only during display and update, with a zero-based 80 by 25 viewport.
pub struct PersonalityContext(pub(crate) backend::Console);

impl PersonalityContext {
    /// True when linked to a Windows static library with ODStat helpers.
    pub fn has_console_helpers() -> bool {
        backend::Console::available()
    }
    /// Register a key for delivery as a personality event.
    pub fn add_key(&mut self, key: OperatorKey) -> Result<()> {
        self.0.add_key(key)
    }
    /// Release a personality key. Application bindings remain protected.
    pub fn remove_key(&mut self, key: OperatorKey) -> Result<bool> {
        self.0.remove_key(key)
    }
    /// Native age calculation, or None when the drop format lacks a usable date.
    pub fn user_age(&self) -> Result<Option<i32>> {
        self.0.user_age()
    }
    /// Copy the shared status scratch text.
    pub fn status_text(&self) -> Result<String> {
        self.0.status_text()
    }
    /// Replace the shared scratch text with up to 79 CP437 bytes.
    pub fn set_status_text(&mut self, text: &str) -> Result<()> {
        self.0.set_status_text(text)
    }
    /// Set the local cursor for display or update.
    pub fn set_cursor(&mut self, row: u16, column: u16) -> Result<()> {
        self.0.set_cursor(row, column)
    }
    /// Set the IBM console attribute.
    pub fn set_attribute(&mut self, attribute: u8) -> Result<()> {
        self.0.set_attribute(attribute)
    }
    /// Write local CP437 bytes with native control character processing.
    pub fn write_bytes(&mut self, bytes: &[u8]) -> Result<()> {
        self.0.write_bytes(bytes)
    }
    /// Write formatted text using strict CP437 conversion.
    pub fn print(&mut self, value: impl fmt::Display) -> Result<()> {
        self.write_bytes(&backend::encode(
            &value.to_string(),
            crate::EncodingErrors::Strict,
        )?)
    }
    /// Copy an inclusive local rectangle in row-major order.
    pub fn read_cells(&self, rect: Rect) -> Result<Vec<Cell>> {
        self.0.read_cells(rect)
    }
    /// Replace an inclusive local rectangle in row-major order.
    pub fn write_cells(&mut self, rect: Rect, cells: &[Cell]) -> Result<()> {
        self.0.write_cells(rect, cells)
    }
}
