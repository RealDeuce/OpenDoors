use crate::{builder::combine, Door, DoorBuilder, Result};

/// CP437 frame glyphs. A zero bottom or right inherits the top or left
/// the next time OpenDoors paints a frame.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub struct Border {
    /// CP437 byte for the top left corner.
    pub upper_left: u8,
    /// Byte repeated along the top edge.
    pub top: u8,
    /// CP437 byte for the top right corner.
    pub upper_right: u8,
    /// Byte repeated down the left edge.
    pub left: u8,
    /// CP437 byte for the bottom left corner.
    pub lower_left: u8,
    /// CP437 byte for the bottom right corner.
    pub lower_right: u8,
    /// Bottom edge byte. Zero reuses the top edge.
    pub bottom: u8,
    /// Right edge byte. Zero reuses the left edge.
    pub right: u8,
}

impl Default for Border {
    fn default() -> Self {
        Self {
            upper_left: 218,
            top: 196,
            upper_right: 191,
            left: 179,
            lower_left: 192,
            lower_right: 217,
            bottom: 0,
            right: 0,
        }
    }
}

/// IBM attributes for built-in chat, prompts, local messages and menus.
#[derive(Debug, Clone, Copy, Eq, PartialEq)]
pub struct DisplayStyle {
    /// Frame characters used when drawing a window.
    pub border: Border,
    /// Attribute for text entered by the operator in chat.
    pub chat_operator: u8,
    /// Attribute for text entered by the caller in chat.
    pub chat_caller: u8,
    /// Attribute for the operator paging prompt.
    pub page_prompt: u8,
    /// Attribute for local message windows.
    pub local_window: u8,
    /// Attribute for popup titles.
    pub menu_title: u8,
    /// Attribute for popup frames.
    pub menu_border: u8,
    /// Attribute for unselected menu labels.
    pub menu_text: u8,
    /// Attribute for shortcuts on unselected items.
    pub menu_hotkey: u8,
    /// Attribute for the highlighted menu label.
    pub menu_selected: u8,
    /// Attribute for the highlighted item's shortcut.
    pub menu_selected_hotkey: u8,
}

impl Default for DisplayStyle {
    fn default() -> Self {
        Self {
            border: Border::default(),
            chat_operator: 0x0c,
            chat_caller: 0x0f,
            page_prompt: 0x0f,
            local_window: 0x19,
            menu_title: 0x74,
            menu_border: 0x70,
            menu_text: 0x70,
            menu_hotkey: 0x7f,
            menu_selected: 0x07,
            menu_selected_hotkey: 0x0f,
        }
    }
}

/// Popup definition in zero-based screen coordinates. A caret marks
/// the shortcut in each label. Without one the first character is used.
#[derive(Debug, Clone, Copy)]
pub struct PopupMenu<'a> {
    /// Top row of the popup frame, starting at zero.
    pub row: u16,
    /// Left column of the popup frame, starting at zero.
    pub column: u16,
    /// Optional caption in the menu border.
    pub title: Option<&'a str>,
    /// Menu labels in display order, borrowed for the menu lifetime.
    pub items: &'a [&'a str],
    /// Let the caller cancel without choosing an item.
    pub allow_cancel: bool,
    /// Report left and right navigation to the surrounding menu bar.
    pub pulldown: bool,
}

impl<'a> PopupMenu<'a> {
    /// Start with an untitled menu requiring a selection.
    pub const fn new(row: u16, column: u16, items: &'a [&'a str]) -> Self {
        Self {
            row,
            column,
            title: None,
            items,
            allow_cancel: false,
            pulldown: false,
        }
    }
}

/// Selection or navigation request from a popup menu.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum PopupResult {
    /// Zero-based index in the supplied label slice.
    Selected(usize),
    /// The caller cancelled a menu that allowed cancellation.
    Cancelled,
    /// Move to the previous pull-down menu.
    Left,
    /// Move to the next pull-down menu.
    Right,
}

impl DoorBuilder {
    /// Set default colors for startup. Frame glyphs are installed after
    /// native initialization, which resets the first six glyphs.
    pub fn display_style(mut self, style: DisplayStyle) -> Self {
        self.style = Some(style);
        self
    }
}

impl Door {
    /// Read the active border characters and built-in text attributes.
    pub fn display_style(&mut self) -> Result<DisplayStyle> {
        self.session.display_style()
    }
    /// Replace the border characters and built-in attributes for future drawing.
    pub fn set_display_style(&mut self, style: DisplayStyle) -> Result<()> {
        self.session.set_display_style(style)
    }

    /// Wait for a selection and restore the covered area immediately.
    pub fn popup_menu(&mut self, menu: PopupMenu<'_>) -> Result<PopupResult> {
        self.session.popup(menu, false)
    }

    /// Keep the menu visible between selections. The first [Popup::choose]
    /// displays it. Returning or unwinding removes any retained menu.
    pub fn with_popup<T>(
        &mut self,
        menu: PopupMenu<'_>,
        work: impl FnOnce(&mut Popup<'_>) -> Result<T>,
    ) -> Result<T> {
        let mut popup = Popup {
            door: self,
            menu,
            retained: false,
        };
        let result = work(&mut popup);
        combine(result, popup.remove())
    }
}

/// A menu scoped to [Door::with_popup]. Child menus use the next free level.
pub struct Popup<'a> {
    door: &'a mut Door,
    menu: PopupMenu<'a>,
    retained: bool,
}
impl Popup<'_> {
    /// Interact with the session, including displaying a nested popup.
    pub fn door(&mut self) -> &mut Door {
        self.door
    }

    /// Select again with the previous highlight. Cancellation or horizontal
    /// navigation dismisses the menu. Choosing again then starts over.
    pub fn choose(&mut self) -> Result<PopupResult> {
        let result = if self.retained {
            self.door.session.resume_popup(false)?
        } else {
            self.door.session.popup(self.menu, true)?
        };
        self.retained = matches!(result, PopupResult::Selected(_));
        Ok(result)
    }

    fn remove(&mut self) -> Result<()> {
        if std::mem::take(&mut self.retained) {
            self.door.session.resume_popup(true)?;
        }
        Ok(())
    }
}

impl Drop for Popup<'_> {
    fn drop(&mut self) {
        let _ = self.remove();
    }
}
