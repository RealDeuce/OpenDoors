use super::{failure, sys, text, Session};
use crate::{
    Door, EditAction, EditedField, EditedText, EditorInput, Error, FieldOptions, MenuAction,
    MultilineOptions, Rect, Result, TextFormat,
};
use std::{
    any::Any,
    cell::Cell,
    ffi::c_void,
    panic::{catch_unwind, resume_unwind, AssertUnwindSafe},
    ptr,
};

fn field_flags(o: FieldOptions, existing: bool, input: EditorInput) -> sys::WORD {
    let mut flags = match input {
        EditorInput::Normal => sys::EDIT_FLAG_NORMAL,
        EditorInput::Cp437 => sys::EDIT_FLAG_CP437,
        EditorInput::Unrestricted => sys::EDIT_FLAG_UNRESTRICTED,
    };
    for (enabled, flag) in [
        (existing, sys::EDIT_FLAG_EDIT_STRING),
        (o.no_redraw, sys::EDIT_FLAG_NO_REDRAW),
        (o.field_mode, sys::EDIT_FLAG_FIELD_MODE),
        (o.strict, sys::EDIT_FLAG_STRICT_INPUT),
        (o.password, sys::EDIT_FLAG_PASSWORD_MODE),
        (o.allow_cancel, sys::EDIT_FLAG_ALLOW_CANCEL),
        (o.require_full, sys::EDIT_FLAG_FILL_STRING),
        (o.auto_enter, sys::EDIT_FLAG_AUTO_ENTER),
        (o.auto_delete, sys::EDIT_FLAG_AUTO_DELETE),
        (o.keep_blank, sys::EDIT_FLAG_KEEP_BLANK),
        (o.fixed_literals, sys::EDIT_FLAG_PERMALITERAL),
        (o.leave_blank, sys::EDIT_FLAG_LEAVE_BLANK),
        (o.show_size, sys::EDIT_FLAG_SHOW_SIZE),
    ] {
        if enabled {
            flags |= flag;
        }
    }
    flags as sys::WORD
}

fn contents(buffer: &[u8]) -> &[u8] {
    &buffer[..buffer.iter().position(|&b| b == 0).unwrap_or(buffer.len())]
}

impl Session {
    pub(crate) fn edit_field(
        &mut self,
        format: &str,
        initial: Option<&[u8]>,
        o: FieldOptions,
        input: EditorInput,
    ) -> Result<EditedField> {
        self.decoder.require_idle()?;
        let mut format = text::encode(format, self.errors)?;
        if format.contains(&0)
            || format.len() >= i32::MAX as usize
            || initial.is_some_and(|s| s.contains(&0))
        {
            return Err(Error::InvalidParameter("field"));
        }
        format.push(0);
        let flags = field_flags(o, initial.is_some(), input);
        let blank = text::encode_char(o.blank, self.errors)?;
        // V6 truncates any starting value to the represented field width.
        let mut value = [0u8; 81];
        if let Some(bytes) = initial {
            let count = bytes.len().min(80);
            value[..count].copy_from_slice(&bytes[..count]);
        }
        // SAFETY: The grammar accepts at most 80 positions. Both writable
        // buffers include the terminator and stay live throughout editing.
        let (outcome, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            // The binding normally asks V6 for wire bytes. The native editor
            // needs one CP437 cell per character on a UTF-8 connection.
            let utf8 = input != EditorInput::Normal && (*ptr).od_cp437_to_utf8_out != 0;
            if utf8 {
                sys::od_set_input_utf8(1);
            }
            let outcome = sys::od_edit_str(
                value.as_mut_ptr().cast(),
                format.as_mut_ptr().cast(),
                i32::from(o.row) + 1,
                i32::from(o.column) + 1,
                o.normal,
                o.highlight,
                blank as _,
                flags,
            );
            if utf8 {
                sys::od_set_input_utf8(0);
            }
            (outcome, (*ptr).od_error)
        })?;
        let action = match u32::from(outcome) {
            sys::EDIT_RETURN_CANCEL => EditAction::Cancelled,
            sys::EDIT_RETURN_ACCEPT => EditAction::Accepted,
            sys::EDIT_RETURN_PREVIOUS => EditAction::Previous,
            sys::EDIT_RETURN_NEXT => EditAction::Next,
            _ => return Err(failure("edit field", code)),
        };
        self.decoder.after_cr = [false; 2];
        Ok(EditedField {
            action,
            bytes: contents(&value).to_vec(),
        })
    }
}

type Menu<'a> = dyn FnMut(&mut Door, &[u8]) -> Result<MenuAction> + 'a;

struct Context<'a> {
    door: &'a mut Door,
    menu: &'a mut Menu<'a>,
    buffer: Vec<u8>,
    utf8: bool,
    error: Option<Error>,
    panic: Option<Box<dyn Any + Send>>,
}

// Both V6 callbacks are synchronous on the calling thread, without a user
// data parameter. The registration spans only od_multiline_edit. Reject
// nested edits even while another Rust menu callback is running.
thread_local! {
    static ACTIVE: Cell<*mut c_void> = const { Cell::new(ptr::null_mut()) };
}

struct Registration;
impl Drop for Registration {
    fn drop(&mut self) {
        ACTIVE.set(ptr::null_mut());
    }
}

unsafe extern "C" fn menu(_: *mut c_void) -> sys::tODEditMenuResult {
    // SAFETY: Registration pins the context on this thread for this call.
    // V6 suspends all access to editor state until this callback returns.
    let context = unsafe { &mut *ACTIVE.get().cast::<Context<'_>>() };
    // A menu can read through the binding's own decoder.
    if context.utf8 {
        // SAFETY: The editor is suspended and the callback owns the session.
        unsafe { sys::od_set_input_utf8(0) };
    }
    let result = catch_unwind(AssertUnwindSafe(|| {
        (context.menu)(context.door, contents(&context.buffer))
    }));
    if context.utf8 {
        // SAFETY: The synchronous callback has returned control to the editor.
        unsafe { sys::od_set_input_utf8(1) };
    }
    match result {
        Ok(Ok(MenuAction::Resume)) => return sys::EDIT_MENU_DO_NOTHING,
        Ok(Ok(MenuAction::Exit)) => {}
        Ok(Err(error)) => context.error = Some(error),
        Err(payload) => context.panic = Some(payload),
    }
    sys::EDIT_MENU_EXIT_EDITOR
}

unsafe extern "C" fn grow(original: *mut c_void, size: sys::UINT) -> *mut c_void {
    // SAFETY: V6 invokes this only during the registered edit and does
    // not retain the old buffer after a successful resize.
    let context = unsafe { &mut *ACTIVE.get().cast::<Context<'_>>() };
    let buffer = &mut context.buffer;
    let size = size as usize;
    if original != buffer.as_mut_ptr().cast()
        || size <= buffer.len()
        || buffer.try_reserve_exact(size - buffer.len()).is_err()
    {
        return ptr::null_mut();
    }
    // Reservation above ensures resizing u8 storage cannot allocate.
    buffer.resize(size, 0);
    buffer.as_mut_ptr().cast()
}

pub(crate) fn edit_multiline(
    door: &mut Door,
    initial: &[u8],
    options: MultilineOptions,
    input: EditorInput,
    mut on_menu: impl FnMut(&mut Door, &[u8]) -> Result<MenuAction>,
) -> Result<EditedText> {
    if !ACTIVE.get().is_null() {
        return Err(Error::Unsupported("nested multiline editor"));
    }
    door.session.decoder.require_idle()?;
    let size = options
        .capacity
        .checked_add(1)
        .and_then(|size| sys::UINT::try_from(size).ok())
        .ok_or(Error::InvalidParameter("editor capacity"))?;
    if initial.contains(&0) || initial.len() > options.capacity {
        return Err(Error::InvalidParameter("initial text"));
    }
    let area = options.area.unwrap_or(Rect::new(0, 0, 79, 22));
    let mut native = sys::tODEditOptions {
        nAreaLeft: i32::from(area.left) + 1,
        nAreaTop: i32::from(area.top) + 1,
        nAreaRight: i32::from(area.right) + 1,
        nAreaBottom: i32::from(area.bottom) + 1,
        TextFormat: match options.format {
            TextFormat::Paragraphs => sys::FORMAT_PARAGRAPH_BREAKS,
            TextFormat::Lines => sys::FORMAT_LINE_BREAKS,
            TextFormat::NoWordWrap => sys::FORMAT_NO_WORDWRAP,
            TextFormat::Ftsc => sys::FORMAT_FTSC_MESSAGE,
        },
        pfMenuCallback: Some(menu),
        pfBufferRealloc: if options.grow { Some(grow) } else { None },
        dwEditFlags: match input {
            EditorInput::Normal => sys::EFLAG_NORMAL,
            EditorInput::Cp437 | EditorInput::Unrestricted => sys::EFLAG_CP437,
        },
        pszFinalBuffer: ptr::null_mut(),
        unFinalBufferSize: 0,
    };

    let mut buffer = Vec::new();
    buffer
        .try_reserve_exact(size as usize)
        .map_err(|_| Error::Native {
            operation: "allocate editor",
            code: sys::ERR_MEMORY as i32,
        })?;
    buffer.extend_from_slice(initial);
    buffer.resize(size as usize, 0);
    // SAFETY: Exclusive session access before handing control to the editor.
    let utf8 = door.session.call(|ptr| unsafe {
        (*ptr).od_error = 0;
        input != EditorInput::Normal && (*ptr).od_cp437_to_utf8_out != 0
    })?;
    door.session.decoder.after_cr = [false; 2];
    let mut context = Context {
        door,
        menu: &mut on_menu,
        utf8,
        buffer,
        error: None,
        panic: None,
    };
    let data = context.buffer.as_mut_ptr();
    ACTIVE.set(ptr::from_mut(&mut context).cast());
    let registration = Registration;
    // SAFETY: Both buffers are writable for the supplied sizes, and the
    // registered context owns the only door borrow until V6 returns. Do
    // not hold a Session::call borrow across the synchronous Rust menu.
    let status = unsafe {
        if utf8 {
            sys::od_set_input_utf8(1);
        }
        let status = sys::od_multiline_edit(data.cast(), size, &mut native);
        if utf8 {
            sys::od_set_input_utf8(0);
        }
        status
    };
    drop(registration);
    if let Some(payload) = context.panic {
        resume_unwind(payload);
    }
    if let Some(error) = context.error {
        return Err(error);
    }
    // SAFETY: V6 has returned. Check for cooperative exit before reading.
    let code = context
        .door
        .session
        .call(|ptr| unsafe { (*ptr).od_error })?;
    if status != sys::OD_MULTIEDIT_SUCCESS as i32 {
        return Err(failure("multiline edit", code));
    }
    let mut bytes = context.buffer;
    if native.pszFinalBuffer != bytes.as_mut_ptr().cast()
        || native.unFinalBufferSize as usize != bytes.len()
    {
        return Err(Error::Unsupported("unexpected editor buffer"));
    }
    let capacity = bytes.len() - 1;
    bytes.truncate(contents(&bytes).len());
    Ok(EditedText { bytes, capacity })
}
