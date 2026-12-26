use super::{failure, sys, text, Session};
use crate::{builder::combine, Cell, Color, Door, Error, Rect, Result, ScrollMode, WindowStyle};
use std::{
    ffi::{c_void, CString},
    ptr::NonNull,
};

// The legacy buffer has a four-byte header and up to 25 rows of 80
// two-byte cells. V6 compares cells through WORD pointers.
pub(crate) struct LocalSnapshot(Box<[u16; 2 + 25 * 80]>);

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
    pub(crate) fn try_set_cursor(&mut self, row: u16, column: u16) -> Result<bool> {
        let mut placed = false;
        // SAFETY: Widen before adding one. A miss has no native error.
        self.command("try set cursor", || unsafe {
            placed = sys::od_try_set_cursor(native(row), native(column)) != 0;
        })?;
        Ok(placed)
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
    fn cell_count(&mut self, r: Rect) -> Result<usize> {
        if r.left > r.right || r.top > r.bottom {
            return Err(Error::InvalidParameter("screen region"));
        }
        // Check the actual window before allocating. Terminal dimensions
        // alone cannot bound a local window or a remote virtual screen.
        self.cell(r.bottom, r.right)?;
        (usize::from(r.right - r.left) + 1)
            .checked_mul(usize::from(r.bottom - r.top) + 1)
            .ok_or(Error::InvalidParameter("screen region"))
    }
    pub(crate) fn read_cells(&mut self, r: Rect) -> Result<Vec<Cell>> {
        let mut words = vec![0u16; self.cell_count(r)?];
        // SAFETY: One aligned two-byte slot per inclusive position. V6
        // checks the window again and retains no reference to the buffer.
        self.boolean("read cells", || unsafe {
            sys::od_gettext(
                native(r.left),
                native(r.top),
                native(r.right),
                native(r.bottom),
                words.as_mut_ptr().cast(),
            )
        })?;
        Ok(words
            .into_iter()
            .map(|word| {
                let [byte, attribute] = word.to_ne_bytes();
                Cell {
                    character: text::character(byte),
                    attribute,
                }
            })
            .collect())
    }
    pub(crate) fn write_cells(&mut self, r: Rect, cells: &[Cell]) -> Result<()> {
        if self.cell_count(r)? != cells.len() {
            return Err(Error::InvalidParameter("screen cell count"));
        }
        let mut words = Vec::with_capacity(cells.len());
        for cell in cells {
            let byte = text::encode_char(cell.character, self.errors)?;
            words.push(u16::from_ne_bytes([byte, cell.attribute]));
        }
        // SAFETY: Exactly one aligned WORD per cell, in character/attribute
        // memory order on either endian. V6 consumes the block synchronously.
        self.boolean("write cells", || unsafe {
            sys::od_puttext(
                native(r.left),
                native(r.top),
                native(r.right),
                native(r.bottom),
                words.as_mut_ptr().cast(),
            )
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
    pub(crate) fn scroll(&mut self, r: Rect, distance: i32, mode: ScrollMode) -> Result<()> {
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
                distance,
                match mode {
                    ScrollMode::Clear => sys::SCROLL_NORMAL,
                    ScrollMode::Overwrite => sys::SCROLL_NO_CLEAR,
                } as u16,
            )
        })
    }
    pub(crate) fn save_local_screen(&mut self) -> Result<LocalSnapshot> {
        let mut snapshot = LocalSnapshot(Box::new([0; 2 + 25 * 80]));
        // SAFETY: V6 checks the 80 by 25 window limit before writing
        // its four header bytes and at most 4000 bytes of screen cells.
        self.boolean("save local screen", || unsafe {
            sys::od_save_screen(snapshot.0.as_mut_ptr().cast())
        })?;
        Ok(snapshot)
    }
    pub(crate) fn restore_local_screen(&mut self, snapshot: &LocalSnapshot) -> Result<()> {
        // SAFETY: Only save_local_screen can create the buffer. Despite
        // the legacy void* signature, V6 only reads it during this call.
        self.boolean("restore local screen", || unsafe {
            sys::od_restore_screen(snapshot.0.as_ptr().cast_mut().cast())
        })
    }
    pub(crate) fn snapshot_size(&mut self) -> Result<u32> {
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

// The guard stays on our stack. Application code can neither forget it
// nor remove a parent window underneath a child.
struct Window<'a> {
    door: &'a mut Door,
    handle: Option<WindowHandle>,
}

impl Window<'_> {
    fn remove(&mut self) -> Result<()> {
        let Some(handle) = self.handle.take() else {
            return Ok(());
        };
        handle.remove(self.door)
    }
}

pub(crate) struct WindowHandle(NonNull<c_void>);
impl WindowHandle {
    pub(crate) fn remove(self, door: &mut Door) -> Result<()> {
        // SAFETY: V6 consumes this unique handle even on a redraw error.
        // The session check prevents native reentry after automatic shutdown.
        door.session.boolean("remove window", || unsafe {
            sys::od_window_remove(self.0.as_ptr())
        })
    }
}

impl Drop for Window<'_> {
    fn drop(&mut self) {
        let _ = self.remove();
    }
}

pub(crate) fn with_window<T>(
    door: &mut Door,
    r: Rect,
    title: &str,
    style: WindowStyle,
    work: impl FnOnce(&mut Door) -> Result<T>,
) -> Result<T> {
    let handle = WindowHandle::open(door, r, title, style)?;
    let mut window = Window {
        door,
        handle: Some(handle),
    };
    let result = work(window.door);
    combine(result, window.remove())
}

impl WindowHandle {
    pub(crate) fn open(door: &mut Door, r: Rect, title: &str, style: WindowStyle) -> Result<Self> {
        if r.right >= 80
            || r.bottom >= 25
            || r.right.saturating_sub(r.left) < 2
            || r.bottom.saturating_sub(r.top) < 2
        {
            return Err(Error::InvalidParameter("window rectangle"));
        }
        let mut title = CString::new(text::encode(title, door.session.errors)?)
            .map_err(|_| Error::InvalidParameter("window title"))?
            .into_bytes_with_nul();
        // SAFETY: The title is writable and terminated for the entire call.
        // V6 checks the active window bounds and retains only its own allocation.
        let handle = door.session.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            let raw = sys::od_window_create(
                native(r.left),
                native(r.top),
                native(r.right),
                native(r.bottom),
                title.as_mut_ptr().cast(),
                style.border,
                style.title,
                style.interior,
                0,
            );
            NonNull::new(raw).ok_or_else(|| failure("create window", (*ptr).od_error))
        })??;
        Ok(Self(handle))
    }
}
