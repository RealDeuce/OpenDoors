use super::{input, milliseconds, sys, Session};
use crate::{
    BitmapEvent, BitmapMode, ByteKey, Error, InputWait, MouseAction, MouseButtons, Result,
};
use std::ptr::NonNull;

pub(crate) struct BitmapHandle {
    handle: NonNull<sys::tODBitmap>,
    mode: BitmapMode,
}

fn result(code: i32) -> Result<()> {
    match code {
        sys::OD_BITMAP_OK => Ok(()),
        sys::OD_BITMAP_UNAVAILABLE => Err(Error::Unsupported("local bitmap")),
        _ => Err(Error::Native {
            operation: "local bitmap",
            code,
        }),
    }
}

fn frame_length(mode: BitmapMode, pixels: &[u8], stride: u32, colors: usize) -> Result<u32> {
    let invalid = Error::InvalidParameter("bitmap frame");
    if stride < mode.width || colors != usize::from(mode.colors) {
        return Err(invalid);
    }
    let length = u32::try_from(pixels.len()).map_err(|_| Error::InvalidParameter("bitmap size"))?;
    if length < mode.width || mode.height - 1 > (length - mode.width) / stride {
        return Err(invalid);
    }
    if colors < 256
        && pixels
            .chunks(stride as usize)
            .take(mode.height as usize)
            .any(|row| {
                row[..mode.width as usize]
                    .iter()
                    .any(|&index| usize::from(index) >= colors)
            })
    {
        return Err(Error::InvalidParameter("palette index"));
    }
    Ok(length)
}

impl Session {
    pub(crate) fn open_bitmap(&mut self, mode: BitmapMode) -> Result<BitmapHandle> {
        if mode.width == 0
            || mode.height == 0
            || mode.width.checked_mul(mode.height).is_none()
            || !(1..=256).contains(&mode.colors)
            || matches!(mode.aspect_ratio, Some((0, _) | (_, 0)))
        {
            return Err(Error::InvalidParameter("bitmap mode"));
        }
        let (aspect_width, aspect_height) = mode.aspect_ratio.unwrap_or_default();
        let request = sys::tODBitmapMode {
            width: mode.width,
            height: mode.height,
            aspect_width,
            aspect_height,
            pixel_format: sys::OD_BITMAP_INDEX8,
            palette_size: mode.colors.into(),
        };
        let mut raw = std::ptr::null_mut();
        // SAFETY: The request and the output slot live for the call. V6
        // accepts at most one active bitmap and issues the handle on success.
        result(self.call(|_| unsafe { sys::od_local_bitmap_open(&request, &mut raw) })?)?;
        Ok(BitmapHandle {
            handle: NonNull::new(raw).ok_or(Error::Initialization)?,
            mode,
        })
    }

    pub(crate) fn present_bitmap(
        &mut self,
        bitmap: &BitmapHandle,
        pixels: &[u8],
        stride: u32,
        palette: &[[u8; 3]],
    ) -> Result<()> {
        let length = frame_length(bitmap.mode, pixels, stride, palette.len())?;
        let colors: Vec<_> = palette
            .iter()
            .map(|&[red, green, blue]| sys::tODBitmapColor { red, green, blue })
            .collect();
        let frame = sys::tODBitmapFrame {
            pixels: pixels.as_ptr(),
            length,
            stride,
            palette: colors.as_ptr(),
        };
        // SAFETY: Both planes meet the opened mode's bounds and stay live
        // until V6 finishes its synchronous copy.
        result(
            self.call(|_| unsafe { sys::od_local_bitmap_present(bitmap.handle.as_ptr(), &frame) })?,
        )
    }

    pub(crate) fn bitmap_pointer(&mut self, bitmap: &BitmapHandle, visible: bool) -> Result<()> {
        // SAFETY: The guard borrows the active session for the handle lifetime.
        result(self.call(|_| unsafe {
            sys::od_local_bitmap_set_pointer_visible(bitmap.handle.as_ptr(), visible.into())
        })?)
    }

    pub(crate) fn wait_bitmap(
        &mut self,
        bitmap: &BitmapHandle,
        wait: InputWait,
    ) -> Result<Option<BitmapEvent>> {
        let ms = match wait {
            InputWait::Poll => 0,
            InputWait::Forever => sys::OD_NO_TIMEOUT,
            InputWait::Timeout(duration) => milliseconds(duration)?,
            InputWait::Until(deadline) => {
                let now = self.elapsed()?;
                if now >= deadline {
                    return Ok(None);
                }
                milliseconds(deadline - now)?
            }
        };
        // SAFETY: This record consists entirely of integers and a C union of
        // integers. Start with a defined buffer even for short event writes.
        let mut event: sys::tODBitmapEvent = unsafe { std::mem::zeroed() };
        // SAFETY: Native wait has a writable event and a live handle. A
        // callback-triggered shutdown is detected before reading any data.
        let code = self.call(|_| unsafe {
            sys::od_local_bitmap_wait(bitmap.handle.as_ptr(), &mut event, ms)
        })?;
        if code == sys::OD_BITMAP_TIMEOUT {
            return Ok(None);
        }
        result(code)?;
        translate(event).map(Some)
    }

    pub(crate) fn close_bitmap(&mut self, bitmap: &BitmapHandle) {
        // SAFETY: Drop runs once. Session::call suppresses this call if
        // native shutdown already released the handle.
        let _ = self.call(|_| unsafe { sys::od_local_bitmap_close(bitmap.handle.as_ptr()) });
    }
}

fn translate(event: sys::tODBitmapEvent) -> Result<BitmapEvent> {
    // SAFETY: V6 sets the tag on success and supplies the corresponding
    // member. Neither close nor an unknown tag accesses the union.
    unsafe {
        match event.type_ {
            sys::OD_BITMAP_CLOSE => Ok(BitmapEvent::Close),
            sys::OD_BITMAP_CHARACTER => Ok(BitmapEvent::Key(ByteKey::Byte(event.data.key))),
            sys::OD_BITMAP_EXTENDED_KEY => Ok(BitmapEvent::Key(ByteKey::Extended(
                input::extended(event.data.key),
            ))),
            sys::OD_BITMAP_MOUSE_BUTTON
            | sys::OD_BITMAP_MOUSE_MOVE
            | sys::OD_BITMAP_MOUSE_WHEEL => {
                let m = event.data.mouse;
                let action = match event.type_ {
                    sys::OD_BITMAP_MOUSE_MOVE => MouseAction::Move,
                    sys::OD_BITMAP_MOUSE_BUTTON => MouseAction::Button,
                    _ => MouseAction::Wheel {
                        horizontal: m.wheel_x,
                        vertical: m.wheel_y,
                    },
                };
                let position = u32::try_from(m.x).ok().zip(u32::try_from(m.y).ok());
                let buttons = MouseButtons {
                    left: m.buttons & sys::OD_BITMAP_MOUSE_LEFT != 0,
                    middle: m.buttons & sys::OD_BITMAP_MOUSE_MIDDLE != 0,
                    right: m.buttons & sys::OD_BITMAP_MOUSE_RIGHT != 0,
                    x1: m.buttons & sys::OD_BITMAP_MOUSE_X1 != 0,
                    x2: m.buttons & sys::OD_BITMAP_MOUSE_X2 != 0,
                };
                Ok(BitmapEvent::Mouse {
                    action,
                    position,
                    buttons,
                })
            }
            _ => Err(Error::Unsupported("bitmap event")),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::Key;

    #[test]
    fn operator_events() {
        let mut event = sys::tODBitmapEvent {
            type_: sys::OD_BITMAP_CHARACTER,
            data: sys::tODBitmapEvent__bindgen_ty_1 { key: 0x82 },
        };
        assert_eq!(
            translate(event).unwrap(),
            BitmapEvent::Key(ByteKey::Byte(0x82))
        );
        event.type_ = sys::OD_BITMAP_EXTENDED_KEY;
        event.data.key = sys::OD_KEY_LEFT as u8;
        assert_eq!(
            translate(event).unwrap(),
            BitmapEvent::Key(ByteKey::Extended(Key::Left))
        );
        event.type_ = sys::OD_BITMAP_CLOSE;
        assert_eq!(translate(event).unwrap(), BitmapEvent::Close);
        event.data.mouse = sys::tODBitmapEvent__bindgen_ty_1__bindgen_ty_1 {
            x: 5,
            y: 2,
            wheel_x: -2,
            wheel_y: 1,
            buttons: 31,
        };
        for (tag, action) in [
            (sys::OD_BITMAP_MOUSE_MOVE, MouseAction::Move),
            (sys::OD_BITMAP_MOUSE_BUTTON, MouseAction::Button),
            (
                sys::OD_BITMAP_MOUSE_WHEEL,
                MouseAction::Wheel {
                    horizontal: -2,
                    vertical: 1,
                },
            ),
        ] {
            event.type_ = tag;
            assert_eq!(
                translate(event).unwrap(),
                BitmapEvent::Mouse {
                    action,
                    position: Some((5, 2)),
                    buttons: MouseButtons {
                        left: true,
                        middle: true,
                        right: true,
                        x1: true,
                        x2: true
                    }
                }
            );
        }
        event.data.mouse.x = -1;
        assert!(matches!(
            translate(event),
            Ok(BitmapEvent::Mouse { position: None, .. })
        ));
    }
}
