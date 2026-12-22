use super::{hooks, sys, text, Session};
use crate::{
    configuration::Handler, ConfigFile, ConfigKeyword, CustomLine, DoorBuilder, Error, Result,
};
use std::{
    cell::RefCell,
    ffi::{c_char, CStr, CString},
    path::PathBuf,
};

thread_local! {
    static HANDLER:RefCell<Option<Handler>>=const{RefCell::new(None)};
}

unsafe extern "C" fn configure() {
    // SAFETY: V6 calls the component once while initializing. This trampoline
    // handles the difference between cdecl callbacks and Win32 stdcall exports.
    unsafe { sys::ODConfigInit() }
}
unsafe extern "C" fn line(keyword: *mut c_char, options: *mut c_char) {
    hooks::protect(|| {
        if let Some(handler) = HANDLER.with_borrow(Clone::clone) {
            let decode = |p| {
                // SAFETY: Both strings are terminated parser buffers alive
                // for this callback. Copy before calling application code.
                unsafe { CStr::from_ptr(p) }
                    .to_bytes()
                    .iter()
                    .copied()
                    .map(text::character)
                    .collect::<String>()
            };
            handler(&decode(keyword), &decode(options));
        }
        Ok(())
    });
}

pub(super) struct Setup {
    filename: Option<CString>,
    keywords: [[c_char; 33]; 49],
    lines: [[c_char; 33]; 25],
}

impl Setup {
    pub(super) fn prepare(config: &DoorBuilder) -> Result<Self> {
        let cfg = &config.configuration;
        let filename = if let Some(ConfigFile::Required(path)) = &cfg.file {
            let bytes = text::path_bytes(path)?;
            if bytes.len() > u16::MAX.into() {
                return Err(Error::InvalidParameter("configuration path"));
            }
            Some(CString::new(bytes).map_err(|_| Error::InvalidParameter("configuration path"))?)
        } else {
            None
        };
        let word = |s: &str| {
            let bytes = text::encode(s, config.encoding_errors)?;
            if bytes
                .iter()
                .any(|b| matches!(b, b' ' | b'\t' | b'\r' | b'\n' | b';'))
            {
                return Err(Error::InvalidParameter("configuration keyword"));
            }
            text::fixed(&bytes, "configuration keyword")
        };
        let mut keywords = [[0; 33]; 49];
        let mut lines = [[0; 33]; 25];
        for (k, s) in &cfg.keywords {
            keywords[*k as usize] = word(s)?
        }
        for (k, s) in &cfg.lines {
            lines[*k as usize] = word(s)?
        }
        Ok(Self {
            filename,
            keywords,
            lines,
        })
    }

    pub(super) unsafe fn install(
        &self,
        ptr: *mut sys::tODControl,
        config: &crate::configuration::Configuration,
    ) {
        // SAFETY: Exclusive initialization. The filename is retained in the
        // session and the native parser runs synchronously on this thread.
        unsafe {
            (*ptr).od_cfg_text = self.keywords;
            (*ptr).od_cfg_lines = self.lines;
            if config.file.is_some() {
                (*ptr).od_config_file = Some(configure);
                if let Some(name) = &self.filename {
                    (*ptr).od_config_filename = name.as_ptr();
                }
                if let Some(callback) = &config.callback {
                    HANDLER.set(Some(callback.clone()));
                    (*ptr).od_config_function = Some(line);
                }
            }
        }
    }
    pub(super) fn finish(self) -> Option<CString> {
        drop(HANDLER.take());
        self.filename
    }
}

impl Session {
    pub(crate) fn config_file(&mut self) -> Result<Option<PathBuf>> {
        // SAFETY: Filename storage is either retained by the session or static.
        self.call(|ptr| unsafe {
            let component = (*ptr).od_config_file;
            if component.is_none() || (*ptr).od_config_filename.is_null() {
                return Ok(None);
            }
            let path = CStr::from_ptr((*ptr).od_config_filename).to_bytes();
            #[cfg(unix)]
            {
                use std::os::unix::ffi::OsStrExt;
                Ok(Some(std::ffi::OsStr::from_bytes(path).into()))
            }
            #[cfg(windows)]
            {
                if !path.is_ascii() {
                    return Err(Error::Encoding);
                }
                Ok(Some(
                    std::str::from_utf8(path)
                        .map_err(|_| Error::Encoding)?
                        .into(),
                ))
            }
        })?
    }
    pub(crate) fn config_keyword(&mut self, key: ConfigKeyword) -> Result<String> {
        let errors = self.errors;
        // SAFETY: The enum selects a bounded character array.
        self.call(|ptr| unsafe { text::field(&(*ptr).od_cfg_text[key as usize], false, errors) })?
    }
    pub(crate) fn custom_line(&mut self, line: CustomLine) -> Result<String> {
        let errors = self.errors;
        // SAFETY: The enum selects a bounded character array.
        self.call(|ptr| unsafe { text::field(&(*ptr).od_cfg_lines[line as usize], false, errors) })?
    }
}
