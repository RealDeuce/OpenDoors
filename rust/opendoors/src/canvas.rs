use crate::{backend::Grid, Destination, Door, LocalTerminal, Result};

/// One display glyph with a classic fallback and explicit palette colors.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Glyph {
    /// A printable Unicode scalar.
    pub character: char,
    /// The application's chosen cell count, one or two.
    pub width: u8,
    /// PC foreground and background attribute.
    pub attribute: u8,
    /// ANSI foreground palette index.
    pub foreground: u8,
    /// ANSI background palette index.
    pub background: u8,
}

/// Explicit presentation capabilities. The default uses CP437 and classic color.
#[derive(Debug, Default, Clone, Copy, PartialEq, Eq)]
pub struct CanvasMode {
    /// Send Unicode text in UTF-8.
    pub utf8: bool,
    /// Use independent 256-color palette indices.
    pub indexed: bool,
    /// Permit double-width glyphs. Requires UTF-8.
    pub wide: bool,
}

/// Effective rendering features for a requested mode and destination.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[non_exhaustive]
pub struct CanvasCapabilities {
    /// Unicode output, including the limited classic Windows fallback.
    pub unicode: bool,
    /// Independent 256-color indices.
    pub indexed: bool,
    /// Two-cell glyphs.
    pub wide: bool,
    /// Only single-cell Unicode in the basic multilingual plane.
    pub bmp_only: bool,
}

/// An independently owned grid with separate local and remote frame history.
pub struct Canvas {
    grid: Grid,
}

impl Canvas {
    /// Allocate a blank canvas without starting a door.
    pub fn new(columns: u16, rows: u16) -> Result<Self> {
        Ok(Self {
            grid: Grid::new(columns, rows)?,
        })
    }
    /// Replace a glyph at zero-based coordinates. Overlapped halves are cleared.
    pub fn put(&mut self, column: u16, row: u16, glyph: Glyph) -> Result<()> {
        self.grid.put(column, row, glyph)
    }
    /// Request a complete repaint on one destination.
    pub fn invalidate(&mut self, target: Destination) -> Result<()> {
        self.grid.invalidate(target)
    }
}

impl Door {
    /// Query the requested projection before painting one session destination.
    pub fn canvas_capabilities(
        &mut self,
        frame: &mut Canvas,
        target: Destination,
        mode: CanvasMode,
    ) -> Result<CanvasCapabilities> {
        self.session
            .canvas_capabilities(&mut frame.grid, target, mode)
    }

    /// Paint changes to a single caller or operator destination.
    pub fn present(
        &mut self,
        frame: &mut Canvas,
        target: Destination,
        mode: CanvasMode,
    ) -> Result<()> {
        self.present_at(frame, target, mode, (0, 0))
    }

    /// Offset and clip a frame. The application owns vacated cells.
    pub fn present_at(
        &mut self,
        frame: &mut Canvas,
        target: Destination,
        mode: CanvasMode,
        origin: (u16, u16),
    ) -> Result<()> {
        self.session.present(&mut frame.grid, target, mode, origin)
    }
}

impl LocalTerminal {
    /// Query the requested projection before painting the editor console.
    pub fn canvas_capabilities(
        &mut self,
        frame: &mut Canvas,
        mode: CanvasMode,
    ) -> Result<CanvasCapabilities> {
        self.editor
            .as_mut()
            .expect("active editor")
            .canvas_capabilities(&mut frame.grid, mode)
    }

    /// Present changes on the editor console without starting a session.
    pub fn present(&mut self, frame: &mut Canvas, mode: CanvasMode) -> Result<()> {
        self.present_at(frame, mode, (0, 0))
    }

    /// Offset and clip an editor frame at a zero-based (column, row).
    pub fn present_at(
        &mut self,
        frame: &mut Canvas,
        mode: CanvasMode,
        origin: (u16, u16),
    ) -> Result<()> {
        self.editor
            .as_mut()
            .expect("active editor")
            .present(&mut frame.grid, mode, origin)
    }
}
