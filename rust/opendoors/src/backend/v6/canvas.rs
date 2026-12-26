use super::{failure, sys, Editor, Session};
use crate::{CanvasCapabilities, CanvasMode, Destination, Error, Glyph, Result};
use std::ptr::NonNull;

pub(crate) struct Grid(NonNull<sys::tODCanvas>);

// SAFETY: The grid is a private heap allocation without session pointers.
// Presentation borrows both owners exclusively.
unsafe impl Send for Grid {}

fn remote(target: Destination) -> Result<bool> {
    match target {
        Destination::Remote => Ok(true),
        Destination::Local => Ok(false),
        Destination::Both => Err(Error::InvalidParameter("single canvas destination")),
    }
}
impl Grid {
    pub(crate) fn new(columns: u16, rows: u16) -> Result<Self> {
        if columns == 0 || rows == 0 || u32::from(columns) * u32::from(rows) > 1048576 {
            return Err(Error::InvalidParameter("canvas size"));
        }
        // SAFETY: Only scalar dimensions cross the boundary. Drop releases this allocation.
        NonNull::new(unsafe { sys::od_canvas_create(columns, rows) })
            .map(Self)
            .ok_or_else(|| failure("allocate canvas", 0))
    }
    pub(crate) fn put(&mut self, x: u16, y: u16, g: Glyph) -> Result<()> {
        let value = sys::tODGlyph {
            scalar: g.character as u32,
            width: g.width,
            attribute: g.attribute,
            foreground: g.foreground,
            background: g.background,
        };
        // SAFETY: Native code validates coordinates and copies the borrowed glyph.
        if unsafe { sys::od_canvas_put(self.0.as_ptr(), x, y, &value) } == 0 {
            return Err(Error::InvalidParameter("canvas glyph"));
        }
        Ok(())
    }
    pub(crate) fn invalidate(&mut self, target: Destination) -> Result<()> {
        let remote = remote(target)?;
        // SAFETY: We hold the sole access to the grid.
        unsafe { sys::od_canvas_invalidate(self.0.as_ptr(), remote.into()) }
        Ok(())
    }
    fn flags(remote: bool, mode: CanvasMode) -> Result<u16> {
        if mode.wide && !mode.utf8 {
            return Err(Error::InvalidParameter("wide glyphs require UTF-8"));
        }
        let mut flags = 0;
        if remote {
            flags |= sys::OD_CANVAS_REMOTE;
        }
        if mode.utf8 {
            flags |= sys::OD_CANVAS_UTF8;
        }
        if mode.indexed {
            flags |= sys::OD_CANVAS_INDEXED;
        }
        if mode.wide {
            flags |= sys::OD_CANVAS_WIDE;
        }
        Ok(flags as u16)
    }
    fn capabilities(
        &mut self,
        terminal: *mut sys::tODTerminal,
        remote: bool,
        mode: CanvasMode,
    ) -> Result<CanvasCapabilities> {
        let flags = Self::flags(remote, mode)?;
        // SAFETY: The canvas and selected terminal are borrowed for this query only.
        let result =
            u32::from(unsafe { sys::od_canvas_capabilities(self.0.as_ptr(), terminal, flags) });
        if result & sys::OD_CANVAS_AVAILABLE == 0 {
            return Err(Error::Unsupported("canvas destination"));
        }
        Ok(CanvasCapabilities {
            unicode: result & (sys::OD_CANVAS_UTF8 | sys::OD_CANVAS_BMP_ONLY) != 0,
            indexed: result & sys::OD_CANVAS_INDEXED != 0,
            wide: result & sys::OD_CANVAS_WIDE != 0,
            bmp_only: result & sys::OD_CANVAS_BMP_ONLY != 0,
        })
    }
    fn render(
        &mut self,
        terminal: *mut sys::tODTerminal,
        remote: bool,
        mode: CanvasMode,
        origin: (u16, u16),
    ) -> Result<()> {
        let flags = Self::flags(remote, mode)?;
        // SAFETY: Callers hold a live terminal or enter the active session.
        // The frame is exclusively borrowed for the synchronous operation.
        if unsafe {
            if origin == (0, 0) {
                sys::od_canvas_present(self.0.as_ptr(), terminal, flags)
            } else {
                sys::od_canvas_present_at(self.0.as_ptr(), terminal, flags, origin.0, origin.1)
            }
        } == 0
        {
            return Err(failure("present canvas", 0));
        }
        Ok(())
    }
}
impl Drop for Grid {
    fn drop(&mut self) {
        // SAFETY: No other owner can access or release this allocation.
        unsafe { sys::od_canvas_free(self.0.as_ptr()) }
    }
}
impl Session {
    pub(crate) fn canvas_capabilities(
        &mut self,
        g: &mut Grid,
        target: Destination,
        mode: CanvasMode,
    ) -> Result<CanvasCapabilities> {
        let remote = remote(target)?;
        self.call(|_| g.capabilities(std::ptr::null_mut(), remote, mode))?
    }

    pub(crate) fn present(
        &mut self,
        g: &mut Grid,
        target: Destination,
        mode: CanvasMode,
        origin: (u16, u16),
    ) -> Result<()> {
        let remote = remote(target)?;
        self.call(|_| g.render(std::ptr::null_mut(), remote, mode, origin))?
    }
}
impl Editor {
    pub(crate) fn canvas_capabilities(
        &mut self,
        g: &mut Grid,
        mode: CanvasMode,
    ) -> Result<CanvasCapabilities> {
        g.capabilities(self.ptr.as_ptr(), false, mode)
    }

    pub(crate) fn present(
        &mut self,
        g: &mut Grid,
        mode: CanvasMode,
        origin: (u16, u16),
    ) -> Result<()> {
        g.render(self.ptr.as_ptr(), false, mode, origin)
    }
}
