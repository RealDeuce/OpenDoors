use crate::{backend, Destination, Door, Error, Rect, Result};
use std::ops::RangeInclusive;

/// Character policy for [Door::edit_field_with_input] and [Door::edit_multiline_with_input].
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub enum EditorInput {
    /// Preserve the native editor's original character rules.
    #[default]
    Normal,
    /// Allow CP437 Latin letters in text classes and all high bytes in printable positions.
    Cp437,
    /// Accept bytes 0x20 through 0xff unchanged in editable positions. Keep literals and commands.
    Unrestricted,
}

/// How a formatted field finished editing.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum EditAction {
    /// The caller accepted the current field contents.
    Accepted,
    /// The native editor restored the starting contents.
    Cancelled,
    /// Move to the previous field in field mode.
    Previous,
    /// Move to the next field in field mode.
    Next,
}

/// One edited byte field. Decode with [crate::Encoding::decode] if appropriate.
#[derive(Clone, Debug, Eq, PartialEq)]
pub struct EditedField {
    /// How the caller left the field.
    pub action: EditAction,
    /// Resulting field contents without the native terminator.
    pub bytes: Vec<u8>,
}

/// Options for [Door::edit_field]. Coordinates are zero-based. Use
/// `..FieldOptions::default()` for ordinary editing.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct FieldOptions {
    /// Zero-based row of the field.
    pub row: u16,
    /// Zero-based column of the first character.
    pub column: u16,
    /// IBM text attribute for the inactive field.
    pub normal: u8,
    /// IBM text attribute while editing.
    pub highlight: u8,
    /// CP437 fill character or password mask.
    pub blank: char,
    /// Skip ordinary initial and final redraws.
    pub no_redraw: bool,
    /// Allow navigation to previous and next fields.
    pub field_mode: bool,
    /// Keep class positions aligned by restricting insertion and deletion.
    pub strict: bool,
    /// Display the mask in place of entered characters.
    pub password: bool,
    /// Permit Escape to cancel and restore the initial value.
    pub allow_cancel: bool,
    /// Accept only a complete field.
    pub require_full: bool,
    /// Try to accept immediately when full.
    pub auto_enter: bool,
    /// Replace the initial value on the first ordinary key.
    pub auto_delete: bool,
    /// Retain fill characters on screen after editing.
    pub keep_blank: bool,
    /// Keep quoted literals visible and fixed in position.
    pub fixed_literals: bool,
    /// Return empty when only leading literals were entered.
    pub leave_blank: bool,
    /// Omit the extra displayed cursor cell.
    pub show_size: bool,
}

impl Default for FieldOptions {
    fn default() -> Self {
        Self {
            row: 0,
            column: 0,
            normal: 7,
            highlight: 14,
            blank: '_',
            no_redraw: false,
            field_mode: false,
            strict: false,
            password: false,
            allow_cancel: false,
            require_full: false,
            auto_enter: false,
            auto_delete: false,
            keep_blank: false,
            fixed_literals: false,
            leave_blank: false,
            show_size: false,
        }
    }
}

/// Line break and wrapping policy in the multiline editor.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub enum TextFormat {
    /// Wrap paragraphs for display without storing soft breaks.
    #[default]
    Paragraphs,
    /// Wrap text and store the resulting line breaks.
    Lines,
    /// Store line breaks without wrapping newly entered text.
    NoWordWrap,
    /// Use CR paragraph breaks and skip FTSC control lines in the display.
    Ftsc,
}

/// What the multiline editor should do after an application menu returns.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum MenuAction {
    /// Return to the edit buffer.
    Resume,
    /// Finish editing and return the buffer to the application.
    Exit,
}

/// Buffer and display options for [Door::edit_multiline].
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct MultilineOptions {
    /// Inclusive, zero-based rectangle. None uses 80 columns by 23 rows.
    pub area: Option<Rect>,
    /// How to wrap text and store line breaks.
    pub format: TextFormat,
    /// Initial capacity in bytes of text. Excludes the reserved terminator.
    pub capacity: usize,
    /// Permit V6 to request additional storage during editing.
    pub grow: bool,
}

impl Default for MultilineOptions {
    fn default() -> Self {
        Self {
            area: None,
            format: TextFormat::default(),
            capacity: 3999,
            grow: false,
        }
    }
}

/// Contents and final usable byte capacity of a multiline edit.
#[derive(Clone, Debug, Eq, PartialEq)]
pub struct EditedText {
    /// Final text without the native terminator.
    pub bytes: Vec<u8>,
    /// Usable bytes after any buffer growth, excluding the terminator.
    pub capacity: usize,
}

impl Door {
    /// Read and echo untranslated bytes, accepting only the inclusive range.
    /// The legacy queue skips LF. Enter (CR) finishes and Backspace erases
    /// one byte regardless of the range. Embedded NUL is preserved.
    pub fn read_line_bytes(
        &mut self,
        capacity: usize,
        range: RangeInclusive<u8>,
    ) -> Result<Vec<u8>> {
        if !(1..=i32::MAX as usize).contains(&capacity) || range.is_empty() {
            return Err(Error::InvalidParameter("input range or length"));
        }
        // The native string routine does not return a length. Track the
        // bytes here so that even an accepted NUL survives the round trip.
        let mut bytes = Vec::new();
        loop {
            match self.read_key_byte()? {
                b'\r' => {
                    self.write_encoded(b"\r\n", Destination::Both)?;
                    return Ok(bytes);
                }
                8 => {
                    if bytes.pop().is_some() {
                        self.write_encoded(b"\x08 \x08", Destination::Both)?;
                    }
                }
                byte if bytes.len() < capacity && range.contains(&byte) => {
                    self.write_encoded(&[byte], Destination::Both)?;
                    bytes.push(byte);
                }
                _ => {}
            }
        }
    }

    /// Edit up to 80 positions using the native format grammar, e.g.
    /// `"###'-'####"`. Pass None to start empty, or initial bytes to edit.
    /// V6 truncates the initial value to the represented width. The field
    /// and trailing working cell must fit before the final window column.
    pub fn edit_field(
        &mut self,
        format: &str,
        initial: Option<&[u8]>,
        options: FieldOptions,
    ) -> Result<EditedField> {
        self.edit_field_with_input(format, initial, options, EditorInput::Normal)
    }

    /// Like [Door::edit_field], with an explicit policy for editable positions.
    pub fn edit_field_with_input(
        &mut self,
        format: &str,
        initial: Option<&[u8]>,
        options: FieldOptions,
        input: EditorInput,
    ) -> Result<EditedField> {
        self.session.edit_field(format, initial, options, input)
    }

    /// Edit a byte document. Escape or Ctrl-Z finishes with the current text.
    pub fn edit_multiline(
        &mut self,
        initial: &[u8],
        options: MultilineOptions,
    ) -> Result<EditedText> {
        self.edit_multiline_with(initial, options, |_, _| Ok(MenuAction::Exit))
    }

    /// Invoke a menu on Escape or Ctrl-Z. The closure borrows the door and
    /// the current text until it chooses to resume or exit. Nested multiline
    /// editing is unsupported. Errors and panics leave the native editor
    /// before returning or resuming unwinding in Rust.
    pub fn edit_multiline_with(
        &mut self,
        initial: &[u8],
        options: MultilineOptions,
        menu: impl FnMut(&mut Door, &[u8]) -> Result<MenuAction>,
    ) -> Result<EditedText> {
        self.edit_multiline_with_input(initial, options, EditorInput::Normal, menu)
    }

    /// Like [Door::edit_multiline_with], with a choice of accepted bytes.
    /// Cp437 and Unrestricted both allow high bytes because there is no field mask.
    /// Use `|_, _| Ok(MenuAction::Exit)` to finish on Escape or Ctrl-Z.
    pub fn edit_multiline_with_input(
        &mut self,
        initial: &[u8],
        options: MultilineOptions,
        input: EditorInput,
        menu: impl FnMut(&mut Door, &[u8]) -> Result<MenuAction>,
    ) -> Result<EditedText> {
        backend::edit_multiline(self, initial, options, input, menu)
    }
}
