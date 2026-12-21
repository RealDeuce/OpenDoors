use crate::{backend, Door, Result};

/// IBM PC palette. A bright background can blink on legacy terminals.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub enum Color {
    Black,
    Blue,
    Green,
    Cyan,
    Red,
    Magenta,
    Brown,
    Grey,
    DarkGrey,
    LightBlue,
    LightGreen,
    LightCyan,
    LightRed,
    LightMagenta,
    Yellow,
    White,
}

/// Inclusive zero-based window coordinates. Operations validate the bounds.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub struct Rect {
    pub left: u16,
    pub top: u16,
    pub right: u16,
    pub bottom: u16,
}
impl Rect {
    pub const fn new(left: u16, top: u16, right: u16, bottom: u16) -> Self {
        Self {
            left,
            top,
            right,
            bottom,
        }
    }
}

/// A cell in the active session screen.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub struct Cell {
    pub character: char,
    pub attribute: u8,
}

/// Opaque drawing state for this process's sole session.
pub struct SavedScreen(backend::Snapshot);

impl Door {
    pub fn set_color(&mut self, foreground: Color, background: Color) -> Result<()> {
        self.session.set_color(foreground, background)
    }
    /// Apply a complete IBM PC color attribute.
    pub fn set_attribute(&mut self, attribute: u8) -> Result<()> {
        self.session.set_attribute(attribute)
    }
    /// The zero-based (row, column) in the active window.
    pub fn cursor(&mut self) -> Result<(u16, u16)> {
        self.session.cursor()
    }
    /// Move within the active window using zero-based coordinates.
    pub fn set_cursor(&mut self, row: u16, column: u16) -> Result<()> {
        self.session.set_cursor(row, column)
    }
    /// Read one zero-based position without moving the cursor.
    pub fn cell(&mut self, row: u16, column: u16) -> Result<Cell> {
        self.session.cell(row, column)
    }
    pub fn clear_screen(&mut self) -> Result<()> {
        self.session.clear_screen()
    }
    /// Erase from the cursor to the end of the current line.
    pub fn clear_line(&mut self) -> Result<()> {
        self.session.clear_line()
    }
    /// V6 boxes must fit in the first 80 columns and 25 rows.
    pub fn draw_box(&mut self, rect: Rect) -> Result<()> {
        self.session.draw_box(rect)
    }
    /// Scroll up by a positive distance, down by a negative one.
    pub fn scroll(&mut self, rect: Rect, distance: i16) -> Result<()> {
        self.session.scroll(rect, distance)
    }
    pub fn save_screen(&mut self) -> Result<SavedScreen> {
        self.session.save_screen().map(SavedScreen)
    }
    pub fn restore_screen(&mut self, screen: &SavedScreen) -> Result<()> {
        self.session.restore_screen(&screen.0)
    }
}
