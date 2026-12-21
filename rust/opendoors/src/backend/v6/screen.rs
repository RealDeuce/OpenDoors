use super::{sys, text, Session};
use crate::{Cell, Color, Error, Rect, Result};

pub(crate) struct Snapshot {
    bytes: Vec<u8>,
    columns: u16,
    rows: u16,
}

fn native(value: u16) -> i32 {
    i32::from(value) + 1
}
fn position(value: i32) -> Result<u16> {
    value
        .checked_sub(1)
        .and_then(|n| u16::try_from(n).ok())
        .ok_or(Error::InvalidParameter("cursor position"))
}

impl Session {
    pub(crate) fn set_color(&mut self, fg: Color, bg: Color) -> Result<()> {
        // SAFETY: Both enum values are four-bit palette indices.
        self.command("color", || unsafe {
            sys::od_set_color(fg as i32, bg as i32)
        })
    }
    pub(crate) fn set_attribute(&mut self, attribute: u8) -> Result<()> {
        // SAFETY: Every byte is a valid IBM attribute.
        self.command("attribute", || unsafe {
            sys::od_set_attrib(attribute.into())
        })
    }
    pub(crate) fn clear_screen(&mut self) -> Result<()> {
        // SAFETY: No arguments or retained state outside the active session.
        self.command("clear screen", || unsafe { sys::od_clr_scr() })
    }
    pub(crate) fn clear_line(&mut self) -> Result<()> {
        // SAFETY: No arguments or retained state outside the active session.
        self.command("clear line", || unsafe { sys::od_clr_line() })
    }
    pub(crate) fn set_cursor(&mut self, row: u16, column: u16) -> Result<()> {
        // SAFETY: Widen before adding one. V6 checks the current window.
        self.command("cursor", || unsafe {
            sys::od_set_cursor(native(row), native(column))
        })
    }
    pub(crate) fn cursor(&mut self) -> Result<(u16, u16)> {
        let (mut y, mut x) = (0, 0);
        // SAFETY: Distinct writable INT slots remain live until return.
        self.command("cursor", || unsafe { sys::od_get_cursor(&mut y, &mut x) })?;
        Ok((position(y)?, position(x)?))
    }
    pub(crate) fn cell(&mut self, row: u16, column: u16) -> Result<Cell> {
        let (x, y) = (native(column), native(row));
        let mut bytes = [0u8; 2];
        // SAFETY: The inclusive single-cell region requires two bytes exactly.
        self.boolean("screen cell", || unsafe {
            sys::od_gettext(x, y, x, y, bytes.as_mut_ptr().cast())
        })?;
        Ok(Cell {
            character: text::character(bytes[0]),
            attribute: bytes[1],
        })
    }
    pub(crate) fn draw_box(&mut self, r: Rect) -> Result<()> {
        if r.left >= r.right || r.top >= r.bottom || r.right >= 80 || r.bottom >= 25 {
            return Err(Error::InvalidParameter("box"));
        }
        // Native box validation alone permits drawing past a smaller window.
        self.cell(r.bottom, r.right)?;
        // SAFETY: The checked, ordered coordinates fit in BYTE after adding one.
        self.boolean("box", || unsafe {
            sys::od_draw_box(
                r.left as u8 + 1,
                r.top as u8 + 1,
                r.right as u8 + 1,
                r.bottom as u8 + 1,
            )
        })
    }
    pub(crate) fn scroll(&mut self, r: Rect, distance: i16) -> Result<()> {
        if r.left > r.right || r.top > r.bottom {
            return Err(Error::InvalidParameter("scroll region"));
        }
        // SAFETY: Ordered edges widened to INT. V6 checks the window before writing.
        self.boolean("scroll", || unsafe {
            sys::od_scroll(
                native(r.left),
                native(r.top),
                native(r.right),
                native(r.bottom),
                distance.into(),
                sys::SCROLL_NORMAL as u16,
            )
        })
    }
    fn snapshot_size(&mut self) -> Result<u32> {
        let mut size = 0;
        // SAFETY: The size query reads the current session, retaining no pointers.
        self.boolean("screen size", || unsafe {
            size = sys::od_save_screen_size();
            (size != 0).into()
        })?;
        Ok(size)
    }
    pub(crate) fn save_screen(&mut self) -> Result<Snapshot> {
        let t = self.terminal()?;
        let size = self.snapshot_size()?;
        let mut bytes = vec![0u8; size as usize];
        // SAFETY: The size-aware API checks capacity again before writing.
        self.boolean("save screen", || unsafe {
            sys::od_save_screen_ex(bytes.as_mut_ptr().cast(), size)
        })?;
        Ok(Snapshot {
            bytes,
            columns: t.columns,
            rows: t.rows,
        })
    }
    pub(crate) fn restore_screen(&mut self, s: &Snapshot) -> Result<()> {
        let t = self.terminal()?;
        let size = self.snapshot_size()?;
        if t.columns != s.columns || t.rows != s.rows || size as usize != s.bytes.len() {
            return Err(Error::InvalidParameter("screen dimensions"));
        }
        // SAFETY: Only this unique session can produce the private buffer.
        // V6 also validates the saved window metadata before applying it.
        self.boolean("restore screen", || unsafe {
            sys::od_restore_screen_ex(s.bytes.as_ptr().cast(), size)
        })
    }
}
