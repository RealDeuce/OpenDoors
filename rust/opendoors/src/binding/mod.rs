//! Owned scopes for a language binding whose context managers span
//! multiple calls. Keep the stack and the single Door together, without
//! storing self-references or extending a callback borrow.
#[cfg(feature = "async")]
pub use crate::async_door::Worker;
use crate::{
    backend::{BitmapHandle, Wait, WindowHandle},
    BitmapEvent, BitmapMode, Door, Error, InputWait, PopupMenu, PopupResult, Rect,
    ReservationStatus, Result, WindowStyle,
};

/// Carry a foreign line editor's pending CRLF state into its next native prompt.
pub fn after_cr(mut options: crate::ReadOptions, local: bool, remote: bool) -> crate::ReadOptions {
    options.after_cr = [local, remote];
    options
}

enum Scope {
    Window(WindowHandle),
    Popup(bool),
    Bitmap(BitmapHandle),
    Ticket(bool),
    Quiet(bool),
}

/// Dynamic counterpart of the stack of native guards.
pub struct Session {
    door: Option<Door>,
    stack: Vec<Scope>,
}

impl Session {
    /// Begin with no open scopes.
    pub fn new(door: Door) -> Self {
        Self {
            door: Some(door),
            stack: Vec::new(),
        }
    }
    /// Access ordinary session operations without transferring ownership.
    pub fn door(&mut self) -> &mut Door {
        self.door.as_mut().expect("active session")
    }
    /// True when shutdown can proceed.
    pub fn is_empty(&self) -> bool {
        self.stack.is_empty()
    }
    /// Recover ownership after closing all scopes.
    pub fn finish(mut self) -> Door {
        self.unwind();
        self.door.take().expect("active session")
    }
    fn unwind(&mut self) {
        while !self.is_empty() {
            let _ = self.pop();
        }
    }
    /// Restore the innermost scope, consuming it even on failure.
    pub fn pop(&mut self) -> Result<()> {
        let scope = self.stack.pop().ok_or(Error::InvalidParameter("scope"))?;
        let door = self.door();
        match scope {
            Scope::Window(handle) => handle.remove(door),
            Scope::Popup(true) => door.session.resume_popup(true).map(|_| ()),
            Scope::Ticket(true) => door.session.end_reservation(),
            Scope::Bitmap(handle) => {
                door.session.close_bitmap(&handle);
                Ok(())
            }
            Scope::Quiet(previous) => door.session.restore_unsolicited_output(previous),
            _ => Ok(()),
        }
    }
    /// Start a suppression scope.
    pub fn suppress(&mut self) -> Result<()> {
        let previous = self.door().set_unsolicited_output(false)?;
        self.stack.push(Scope::Quiet(previous));
        Ok(())
    }
    /// Open a framed window.
    pub fn window(&mut self, rect: Rect, title: &str, style: WindowStyle) -> Result<()> {
        let handle = WindowHandle::open(self.door(), rect, title, style)?;
        self.stack.push(Scope::Window(handle));
        Ok(())
    }
    /// Reserve a level for a retained popup.
    pub fn popup(&mut self) {
        self.stack.push(Scope::Popup(false));
    }
    /// Display the supplied menu or resume the innermost retained menu.
    pub fn choose(&mut self, menu: PopupMenu<'_>) -> Result<PopupResult> {
        let Some(Scope::Popup(retained)) = self.stack.last_mut() else {
            return Err(Error::InvalidParameter("popup scope"));
        };
        let door = self.door.as_mut().expect("active session");
        let value = if *retained {
            door.session.resume_popup(false)?
        } else {
            door.session.popup(menu, true)?
        };
        *retained = matches!(value, PopupResult::Selected(_));
        Ok(value)
    }
    /// Join a reservation queue. A session can hold only one ticket.
    pub fn request(&mut self, name: &str) -> Result<()> {
        if self.stack.iter().any(|s| matches!(s, Scope::Ticket(_))) {
            return Err(Error::InvalidParameter("outstanding reservation"));
        }
        self.door().session.request_reservation(name)?;
        self.stack.push(Scope::Ticket(true));
        Ok(())
    }
    /// Check for acquisition. A registry failure detaches the ticket.
    pub fn acquired(&mut self, wait: InputWait) -> Result<bool> {
        let Some(Scope::Ticket(active @ true)) = self.stack.last_mut() else {
            return Err(Error::InvalidParameter("reservation scope"));
        };
        let session = &mut self.door.as_mut().expect("active session").session;
        let wait = match wait {
            InputWait::Forever => session.wait(None)?,
            InputWait::Poll => Wait::Relative(0),
            InputWait::Timeout(duration) => Wait::relative(duration)?,
            InputWait::Until(deadline) => Wait::until(deadline)?,
        };
        let result = session.wait_reservation(wait);
        *active = result.is_ok();
        Ok(result? == ReservationStatus::Acquired)
    }
    /// Enter local indexed graphics.
    pub fn bitmap(&mut self, mode: BitmapMode) -> Result<()> {
        let handle = self.door().session.open_bitmap(mode)?;
        self.stack.push(Scope::Bitmap(handle));
        Ok(())
    }
    fn display(&mut self) -> Result<(&mut Door, &BitmapHandle)> {
        let Some(Scope::Bitmap(handle)) = self.stack.last() else {
            return Err(Error::InvalidParameter("bitmap scope"));
        };
        Ok((self.door.as_mut().expect("active session"), handle))
    }
    /// Submit a complete indexed image.
    pub fn present(&mut self, pixels: &[u8], stride: u32, palette: &[[u8; 3]]) -> Result<()> {
        let (d, h) = self.display()?;
        d.session.present_bitmap(h, pixels, stride, palette)
    }
    /// Change pointer visibility.
    pub fn pointer(&mut self, visible: bool) -> Result<()> {
        let (d, h) = self.display()?;
        d.session.bitmap_pointer(h, visible)
    }
    /// Read local graphics input.
    pub fn wait(&mut self, wait: InputWait) -> Result<Option<BitmapEvent>> {
        let (d, h) = self.display()?;
        d.session.wait_bitmap(h, wait)
    }
}
impl Drop for Session {
    fn drop(&mut self) {
        self.unwind();
    }
}
