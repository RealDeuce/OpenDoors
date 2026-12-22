use super::{failure, sys, text, Session};
use crate::{Border, DisplayStyle, Error, PopupMenu, PopupResult, Result};
use std::ffi::{c_char, CString};

pub(super) unsafe fn colors(ptr: *mut sys::tODControl, style: DisplayStyle) {
    // SAFETY: The caller owns the pre-init or live control block.
    unsafe {
        (*ptr).od_chat_color1 = style.chat_operator;
        (*ptr).od_chat_color2 = style.chat_caller;
        (*ptr).od_continue_col = style.page_prompt;
        (*ptr).od_local_win_col = style.local_window;
        (*ptr).od_menu_title_col = style.menu_title;
        (*ptr).od_menu_border_col = style.menu_border;
        (*ptr).od_menu_text_col = style.menu_text;
        (*ptr).od_menu_key_col = style.menu_hotkey;
        (*ptr).od_menu_highlight_col = style.menu_selected;
        (*ptr).od_menu_highkey_col = style.menu_selected_hotkey;
    }
}

pub(super) fn glyphs(b: Border) -> [c_char; 8] {
    [
        b.upper_left,
        b.top,
        b.upper_right,
        b.left,
        b.lower_left,
        b.lower_right,
        b.bottom,
        b.right,
    ]
    .map(|v| v as c_char)
}

impl Session {
    pub(crate) fn display_style(&mut self) -> Result<DisplayStyle> {
        // SAFETY: Only by-value copies of active control fields.
        self.call(|ptr| unsafe {
            let [upper_left, top, upper_right, left, lower_left, lower_right, bottom, right] =
                (*ptr).od_box_chars.map(|v| v as u8);
            DisplayStyle {
                border: Border {
                    upper_left,
                    top,
                    upper_right,
                    left,
                    lower_left,
                    lower_right,
                    bottom,
                    right,
                },
                chat_operator: (*ptr).od_chat_color1,
                chat_caller: (*ptr).od_chat_color2,
                page_prompt: (*ptr).od_continue_col,
                local_window: (*ptr).od_local_win_col,
                menu_title: (*ptr).od_menu_title_col,
                menu_border: (*ptr).od_menu_border_col,
                menu_text: (*ptr).od_menu_text_col,
                menu_hotkey: (*ptr).od_menu_key_col,
                menu_selected: (*ptr).od_menu_highlight_col,
                menu_selected_hotkey: (*ptr).od_menu_highkey_col,
            }
        })
    }

    pub(crate) fn set_display_style(&mut self, style: DisplayStyle) -> Result<()> {
        // SAFETY: Exclusive access to the active control block.
        self.call(|ptr| unsafe {
            colors(ptr, style);
            (*ptr).od_box_chars = glyphs(style.border);
        })
    }

    pub(crate) fn popup(&mut self, menu: PopupMenu<'_>, keep: bool) -> Result<PopupResult> {
        if self.popups >= 11 || !(1..=21).contains(&menu.items.len()) {
            return Err(Error::InvalidParameter("popup limits"));
        }
        let title = menu
            .title
            .map(|t| text::encode(t, self.errors))
            .transpose()?;
        let mut width = title.as_ref().map_or(0, |t| t.len() + 2);
        let mut items = Vec::new();
        for item in menu.items {
            let bytes = text::encode(item, self.errors)?;
            let markers = bytes.iter().filter(|&&b| b == b'^').count();
            if bytes.contains(&b'|') || bytes.ends_with(b"^") || markers > 1 {
                return Err(Error::InvalidParameter("popup label"));
            }
            width = width.max(bytes.len() - markers);
            items.extend_from_slice(&bytes);
            items.push(b'|');
        }
        if width > 76
            || usize::from(menu.column) + width + 4 > 80
            || usize::from(menu.row) + menu.items.len() + 2 > 25
        {
            return Err(Error::InvalidParameter("popup bounds"));
        }
        let terminated = |bytes| {
            CString::new(bytes)
                .map(CString::into_bytes_with_nul)
                .map_err(|_| Error::InvalidParameter("popup text"))
        };
        let mut flags = sys::MENU_NORMAL;
        if menu.allow_cancel {
            flags |= sys::MENU_ALLOW_CANCEL;
        }
        if menu.pulldown {
            flags |= sys::MENU_PULLDOWN;
        }
        if keep {
            flags |= sys::MENU_KEEP;
        }
        let choice = self.run_popup(
            title.map(terminated).transpose()?,
            Some(terminated(items)?),
            menu.column,
            menu.row,
            self.popups,
            flags,
        )?;
        if keep && matches!(choice, PopupResult::Selected(_)) {
            self.popups += 1;
        }
        Ok(choice)
    }

    pub(crate) fn resume_popup(&mut self, destroy: bool) -> Result<PopupResult> {
        let level = self
            .popups
            .checked_sub(1)
            .ok_or(Error::InvalidParameter("popup level"))?;
        let flags = if destroy {
            sys::MENU_DESTROY
        } else {
            sys::MENU_KEEP
        };
        let choice = self.run_popup(None, None, 0, 0, level, flags)?;
        if !matches!(choice, PopupResult::Selected(_)) {
            self.popups = level;
        }
        Ok(choice)
    }

    fn run_popup(
        &mut self,
        mut title: Option<Vec<u8>>,
        mut text: Option<Vec<u8>>,
        column: u16,
        row: u16,
        level: u8,
        flags: u32,
    ) -> Result<PopupResult> {
        let arg = |s: &mut Option<Vec<u8>>| {
            s.as_mut()
                .map_or(std::ptr::null_mut(), |s| s.as_mut_ptr().cast())
        };
        // SAFETY: Both optional buffers are writable and terminated through
        // the call. V6 retains its own item copies. Only a retained level
        // is resumed or destroyed with null text.
        self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            match sys::od_popup_menu(
                arg(&mut title),
                arg(&mut text),
                i32::from(column) + 1,
                i32::from(row) + 1,
                level.into(),
                flags as u16,
            ) {
                sys::POPUP_LEFT => Ok(PopupResult::Left),
                sys::POPUP_RIGHT => Ok(PopupResult::Right),
                0 => Ok(PopupResult::Cancelled),
                n if n > 0 => Ok(PopupResult::Selected((n - 1) as usize)),
                _ => Err(failure("popup menu", (*ptr).od_error)),
            }
        })?
    }
}
