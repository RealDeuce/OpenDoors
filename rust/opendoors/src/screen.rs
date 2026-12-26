use crate::{backend, Door, Result};

/// IBM PC palette. A bright background can blink on legacy terminals.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub enum Color {
    /// IBM palette index 0, black.
    Black,
    /// IBM palette index 1, blue.
    Blue,
    /// IBM palette index 2, green.
    Green,
    /// IBM palette index 3, cyan.
    Cyan,
    /// IBM palette index 4, red.
    Red,
    /// IBM palette index 5, magenta.
    Magenta,
    /// IBM palette index 6, brown.
    Brown,
    /// IBM palette index 7, light grey.
    Grey,
    /// IBM palette index 8, dark grey.
    DarkGrey,
    /// IBM palette index 9, bright blue.
    LightBlue,
    /// IBM palette index 10, bright green.
    LightGreen,
    /// IBM palette index 11, bright cyan.
    LightCyan,
    /// IBM palette index 12, bright red.
    LightRed,
    /// IBM palette index 13, bright magenta.
    LightMagenta,
    /// IBM palette index 14, yellow.
    Yellow,
    /// IBM palette index 15, bright white.
    White,
}

/// Inclusive zero-based window coordinates. Operations validate the bounds.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub struct Rect {
    /// First column included.
    pub left: u16,
    /// First row included.
    pub top: u16,
    /// Last column included.
    pub right: u16,
    /// Last row included.
    pub bottom: u16,
}
impl Rect {
    /// Construct an inclusive rectangle from opposite corners. A single cell has equal endpoints.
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
    /// One glyph representable in a CP437 screen cell.
    pub character: char,
    /// IBM byte combining foreground, background and intensity or blink.
    pub attribute: u8,
}

/// Complete IBM text attributes for a temporary text window.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct WindowStyle {
    /// Attribute for the frame characters.
    pub border: u8,
    /// Attribute for the title in the frame.
    pub title: u8,
    /// Attribute used to fill the inside of the window.
    pub interior: u8,
}

impl Default for WindowStyle {
    /// White border, yellow title and light grey interior on blue.
    fn default() -> Self {
        Self {
            border: 0x1f,
            title: 0x1e,
            interior: 0x17,
        }
    }
}

/// Opaque drawing state for this process's sole session.
pub struct SavedScreen(backend::Snapshot);

/// A legacy snapshot of the operator's 80-column text window.
/// Restore it with [Door::restore_local_screen].
pub struct LocalScreen(backend::LocalSnapshot);

/// How to handle rows exposed by a vertical scroll.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub enum ScrollMode {
    /// Blank the exposed rows in the current attribute.
    #[default]
    Clear,
    /// The application will overwrite every exposed cell immediately.
    /// ANSI skips clearing. AVATAR still clears the rows.
    Overwrite,
}

impl Door {
    /// Select foreground and background colors. Bright backgrounds can blink on older terminals.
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
    /// Return false if the zero-based position no longer fits the window
    /// or the terminal's addressing range. Other errors propagate.
    pub fn try_set_cursor(&mut self, row: u16, column: u16) -> Result<bool> {
        self.session.try_set_cursor(row, column)
    }
    /// Read one zero-based position without moving the cursor.
    pub fn cell(&mut self, row: u16, column: u16) -> Result<Cell> {
        self.session.cell(row, column)
    }
    /// Copy a rectangle in row-major order without moving the cursor.
    /// The returned cells remain valid across subsequent screen changes.
    pub fn read_cells(&mut self, rect: Rect) -> Result<Vec<Cell>> {
        self.session.read_cells(rect)
    }
    /// Write one cell per position, left to right and top to bottom.
    /// The length must match the inclusive rectangle exactly. All characters
    /// are encoded before drawing, using the configured CP437 error policy.
    ///
    /// ```no_run
    /// # use opendoors::{Door, Rect, Result};
    /// # fn highlight(door: &mut Door) -> Result<()> {
    /// let label = Rect::new(2, 1, 11, 1);
    /// let mut cells = door.read_cells(label)?;
    /// for cell in &mut cells {
    ///     cell.attribute = 0x1e;
    /// }
    /// door.write_cells(label, &cells)
    /// # }
    /// ```
    pub fn write_cells(&mut self, rect: Rect, cells: &[Cell]) -> Result<()> {
        self.session.write_cells(rect, cells)
    }
    /// Clear according to the active session policy and caller preference.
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
    /// Draw a bordered window and restore the covered cells when work
    /// returns. Nested windows close in reverse order. Pass an empty title
    /// to omit it. The window needs at least three rows and three columns
    /// within the first 80 by 25 cells. Coordinates remain screen-relative.
    /// Restoration does not reset the cursor or current attribute.
    ///
    /// ```no_run
    /// # use opendoors::{Door, Rect, Result, WindowStyle};
    /// # fn prompt(door: &mut Door) -> Result<char> {
    /// door.with_window(Rect::new(1, 1, 25, 5), "Confirm", WindowStyle::default(), |door| {
    ///     door.set_cursor(3, 3)?;
    ///     door.print("Continue? [Y/N]")?;
    ///     door.answer("YN")
    /// })
    /// # }
    /// ```
    pub fn with_window<T>(
        &mut self,
        rect: Rect,
        title: &str,
        style: WindowStyle,
        work: impl FnOnce(&mut Door) -> Result<T>,
    ) -> Result<T> {
        backend::with_window(self, rect, title, style, work)
    }
    /// Scroll up by a positive distance, down by a negative one.
    pub fn scroll(&mut self, rect: Rect, distance: i16) -> Result<()> {
        self.scroll_with(rect, distance.into(), ScrollMode::Clear)
    }
    /// Scroll up for positive distances, down for negative ones. The distance
    /// is limited to the rectangle height. See [ScrollMode] for exposed rows.
    pub fn scroll_with(&mut self, rect: Rect, distance: i32, mode: ScrollMode) -> Result<()> {
        self.session.scroll(rect, distance, mode)
    }
    /// Native buffer size in bytes for the next [Self::save_screen] at the
    /// current dimensions. The snapshot owns its own allocation.
    pub fn screen_snapshot_size(&mut self) -> Result<usize> {
        Ok(self.session.snapshot_size()? as usize)
    }
    /// Capture the session screen, cursor, window and drawing state.
    pub fn save_screen(&mut self) -> Result<SavedScreen> {
        self.session.save_screen().map(SavedScreen)
    }
    /// Redraw a snapshot from this session and restore its drawing state.
    pub fn restore_screen(&mut self, screen: &SavedScreen) -> Result<()> {
        self.session.restore_screen(&screen.0)
    }
    /// Save the local operator window, including cursor and attribute. The
    /// window must span columns 0 through 79 and have at most 25 rows.
    /// Use [Self::save_screen] to capture the caller's entire virtual screen.
    pub fn save_local_screen(&mut self) -> Result<LocalScreen> {
        self.session.save_local_screen().map(LocalScreen)
    }
    /// Restore a legacy local snapshot. In remote mode this also sends the
    /// restored contents to the caller. A shorter window retains the bottom
    /// rows. Plain text mode reconstructs text up to the saved cursor.
    pub fn restore_local_screen(&mut self, screen: &LocalScreen) -> Result<()> {
        self.session.restore_local_screen(&screen.0)
    }
}
