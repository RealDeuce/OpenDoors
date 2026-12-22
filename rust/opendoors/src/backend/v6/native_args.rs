use super::{failure, hooks, sys, text};
use crate::{
    native_args::{Handlers, Input},
    DoorBuilder, Error, Result,
};
use std::{
    cell::RefCell,
    ffi::{c_char, CStr, CString},
    ptr,
};

thread_local! {
    static HANDLERS:RefCell<Handlers>=RefCell::new(Handlers::default());
}

unsafe fn decode(p: *const c_char) -> String {
    // SAFETY: V6 supplies terminated strings for all parser callbacks.
    unsafe { CStr::from_ptr(p) }
        .to_bytes()
        .iter()
        .copied()
        .map(text::character)
        .collect()
}

unsafe extern "C" fn flag(p: *const c_char) -> sys::BOOL {
    hooks::protect(|| {
        let handler = HANDLERS.with_borrow(|h| h.flag.clone());
        // SAFETY: Copy the temporary keyword during the callback.
        Ok(handler.is_some_and(|f| f(&unsafe { decode(p) })))
    })
    .unwrap_or(true)
    .into()
}
unsafe extern "C" fn option(p: *mut c_char, v: *mut c_char) {
    hooks::protect(|| {
        if let Some(f) = HANDLERS.with_borrow(|h| h.option.clone()) {
            // SAFETY: Both temporary strings are live through this call.
            unsafe { f(&decode(p), &decode(v)) }
        }
        Ok(())
    });
}
unsafe extern "C" fn help() {
    hooks::protect(|| {
        if let Some(f) = HANDLERS.with_borrow(|h| h.help.clone()) {
            f()
        }
        Ok(())
    });
}

pub(super) struct Setup {
    args: Vec<CString>,
    #[cfg(windows)]
    tail: Option<CString>,
    help: Option<CString>,
    handlers: Handlers,
}

impl Setup {
    pub(super) fn prepare(config: &DoorBuilder) -> Result<Option<Self>> {
        let line = &config.command_line;
        let Some(input) = &line.input else {
            return Ok(None);
        };
        let arg = |bytes: &[u8]| {
            CString::new(bytes).map_err(|_| Error::InvalidParameter("native command line"))
        };
        let mut args = vec![arg(b"door")?];
        #[cfg(windows)]
        let mut tail = None;
        match input {
            Input::Console(values) => {
                for value in values {
                    let bytes = value.as_encoded_bytes();
                    if cfg!(windows) && !bytes.is_ascii() {
                        return Err(Error::Encoding);
                    }
                    args.push(arg(bytes)?);
                }
            }
            Input::Bytes(values) => {
                for value in values {
                    args.push(arg(value)?)
                }
            }
            Input::Windows(bytes) => {
                let command = arg(bytes)?;
                #[cfg(unix)]
                {
                    drop(command);
                    return Err(Error::Unsupported("WinMain command line"));
                }
                #[cfg(windows)]
                {
                    tail = Some(command);
                }
            }
        }
        if args.len() >= i32::MAX as usize {
            return Err(Error::InvalidParameter("argument count"));
        }
        let help = line
            .help
            .as_ref()
            .map(|s| arg(&text::encode(s, config.encoding_errors)?))
            .transpose()?;
        Ok(Some(Self {
            args,
            #[cfg(windows)]
            tail,
            help,
            handlers: line.handlers.clone(),
        }))
    }

    pub(super) unsafe fn parse(self, ptr: *mut sys::tODControl) -> Result<()> {
        let argc = self.args.len() as sys::INT;
        let mut argv: Vec<_> = self
            .args
            .iter()
            .map(|s| s.as_ptr().cast_mut())
            .chain([ptr::null_mut()])
            .collect();
        // SAFETY: The caller owns the startup claim. Arguments and help stay
        // live for this synchronous read-only parse. Clear transient pointers
        // and release application callbacks before returning.
        unsafe {
            let original = ((*ptr).od_open_handle, (*ptr).od_use_socket);
            if self.handlers.flag.is_some() {
                (*ptr).od_cmd_line_flag_handler = Some(flag)
            }
            if self.handlers.option.is_some() {
                (*ptr).od_cmd_line_handler = Some(option)
            }
            if self.handlers.help.is_some() {
                (*ptr).od_cmd_line_help_func = Some(help)
            }
            if let Some(text) = &self.help {
                (*ptr).od_cmd_line_help = text.as_ptr()
            }
            HANDLERS.set(self.handlers);
            #[cfg(unix)]
            sys::od_parse_cmd_line(argc, argv.as_mut_ptr());
            #[cfg(windows)]
            if let Some(tail) = self.tail {
                sys::od_parse_cmd_line(tail.as_ptr().cast_mut());
            } else {
                sys::od_parse_cmd_line_cons(argc, argv.as_mut_ptr());
            }
            (*ptr).od_cmd_line_flag_handler = None;
            (*ptr).od_cmd_line_handler = None;
            (*ptr).od_cmd_line_help_func = None;
            (*ptr).od_cmd_line_help = ptr::null();
            drop(HANDLERS.take());
            hooks::take_error()?;
            if (*ptr).od_error != 0 {
                return Err(failure("native command line", (*ptr).od_error));
            }
            // A decimal argument cannot transfer ownership of a Rust resource.
            if original != ((*ptr).od_open_handle, (*ptr).od_use_socket) {
                return Err(Error::InvalidParameter("unowned communications handle"));
            }
        }
        Ok(())
    }
}
