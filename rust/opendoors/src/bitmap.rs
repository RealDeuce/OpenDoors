use crate::{backend, ByteKey, Door, InputWait, Result};

/// Indexed local graphics. One byte per pixel, up to 256 colors.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct BitmapMode {
    /// Logical image width in pixels.
    pub width: u32,
    /// Logical image height in pixels.
    pub height: u32,
    /// Number of palette entries addressable by the pixel buffer.
    pub colors: u16,
    /// None fits the logical image without changing its proportions.
    pub aspect_ratio: Option<(u32, u32)>,
}

impl BitmapMode {
    /// Request square pixels. Dimensions and palette size are checked on open.
    pub const fn new(width: u32, height: u32, colors: u16) -> Self {
        Self {
            width,
            height,
            colors,
            aspect_ratio: None,
        }
    }
    /// Fit the image into a rectangle with this positive width-to-height ratio.
    pub const fn aspect(mut self, width: u32, height: u32) -> Self {
        self.aspect_ratio = Some((width, height));
        self
    }
}

/// Mouse buttons currently held, including both side buttons.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub struct MouseButtons {
    /// Primary mouse button is held.
    pub left: bool,
    /// Middle mouse button is held.
    pub middle: bool,
    /// Secondary mouse button is held.
    pub right: bool,
    /// First side button is held.
    pub x1: bool,
    /// Second side button is held.
    pub x2: bool,
}

/// Change reported by a local pointer event.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum MouseAction {
    /// Pointer motion, including dragging with a button held.
    Move,
    /// A button changed state. Compare the button snapshot with the previous event.
    Button,
    /// Signed wheel motion along each axis.
    Wheel {
        /// Horizontal wheel delta reported by the local display.
        horizontal: i32,
        /// Vertical wheel delta reported by the local display.
        vertical: i32,
    },
}

/// Input from the operator window. Remote input remains on the door queue.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum BitmapEvent {
    /// A key from the local graphics window, before text decoding.
    Key(ByteKey),
    /// A pointer change with the current coordinates and button state.
    Mouse {
        /// Change that triggered this event.
        action: MouseAction,
        /// Zero-based logical pixel coordinates, absent outside the image.
        position: Option<(u32, u32)>,
        /// All buttons held at the time of the event.
        buttons: MouseButtons,
    },
    /// Drop the bitmap before returning to text or opening another.
    Close,
}

/// Exclusive operator display. Dropping restores the text display and pointer.
#[must_use]
pub struct Bitmap<'door> {
    door: &'door mut Door,
    handle: backend::BitmapHandle,
}

impl Door {
    /// Switch the operator window to indexed graphics. Returns
    /// [crate::Error::Unsupported] without an appropriate local display.
    pub fn open_bitmap(&mut self, mode: BitmapMode) -> Result<Bitmap<'_>> {
        let handle = self.session.open_bitmap(mode)?;
        Ok(Bitmap { door: self, handle })
    }
}

impl Bitmap<'_> {
    /// Borrow the session for caller input, terminal output or timekeeping.
    pub fn door(&mut self) -> &mut Door {
        self.door
    }

    /// Present a complete image. Each visible pixel indexes one RGB triple.
    /// Stride includes row padding. Padding after the last row is optional.
    pub fn present(&mut self, pixels: &[u8], stride: u32, palette: &[[u8; 3]]) -> Result<()> {
        self.door
            .session
            .present_bitmap(&self.handle, pixels, stride, palette)
    }

    /// Show or hide the host pointer over the image without disabling input.
    pub fn set_pointer_visible(&mut self, visible: bool) -> Result<()> {
        self.door.session.bitmap_pointer(&self.handle, visible)
    }

    /// Wait for an operator event. An empty poll or timeout returns None.
    pub fn wait(&mut self, wait: InputWait) -> Result<Option<BitmapEvent>> {
        self.door.session.wait_bitmap(&self.handle, wait)
    }

    /// Release the bitmap and return the operator window to text mode.
    pub fn close(self) {
        drop(self);
    }
}

impl Drop for Bitmap<'_> {
    fn drop(&mut self) {
        self.door.session.close_bitmap(&self.handle);
    }
}
