use super::{sys, text, Session};
use crate::{
    DoorBuilder, EncodingErrors, Error, LegacySettings, ProgramInfo, Result, WindowOptions,
};
use std::{ffi::c_char, time::Duration};

pub(super) struct Setup {
    copyright: [c_char; 40],
    legacy: Legacy,
    #[cfg(windows)]
    icon: sys::HICON,
}

struct Legacy {
    name: [c_char; 36],
    path: [c_char; 80],
    latency: u32,
}

impl Legacy {
    fn prepare(settings: &LegacySettings, errors: EncodingErrors) -> Result<Self> {
        let latency = u32::try_from(settings.max_key_latency.as_millis())
            .map_err(|_| Error::InvalidParameter("key latency"))?;
        if Duration::from_millis(latency.into()) != settings.max_key_latency {
            return Err(Error::InvalidParameter("key latency"));
        }
        Ok(Self {
            name: text::fixed(
                &text::encode(&settings.registration_name, errors)?,
                "registration name",
            )?,
            path: match &settings.swap_path {
                Some(path) => text::fixed(text::path_bytes(path)?, "swap path")?,
                None => [0; 80],
            },
            latency,
        })
    }

    unsafe fn install(self, ptr: *mut sys::tODControl, settings: &LegacySettings) {
        // SAFETY: Exclusive access to the control record. Arrays are copied by value.
        unsafe {
            (*ptr).od_reg_name = self.name;
            (*ptr).od_reg_key = settings.registration_key;
            (*ptr).od_nocopyright = settings.no_copyright.into();
            (*ptr).od_max_key_latency = self.latency;
            (*ptr).od_swapping_disable = settings.swapping_disabled.into();
            (*ptr).od_swapping_noems = settings.no_ems.into();
            (*ptr).od_swapping_path = self.path;
        }
    }
}

impl Setup {
    pub(super) fn prepare(config: &DoorBuilder) -> Result<Self> {
        #[cfg(unix)]
        if config.window.is_some() {
            return Err(Error::Unsupported("Windows frame"));
        }
        Ok(Self {
            copyright: text::fixed(
                &text::encode(&config.copyright, config.encoding_errors)?,
                "program copyright",
            )?,
            legacy: Legacy::prepare(&config.legacy, config.encoding_errors)?,
            #[cfg(windows)]
            icon: load_icon(config.window.as_ref().and_then(|w| w.icon.as_ref()))?,
        })
    }

    pub(super) unsafe fn install(self, ptr: *mut sys::tODControl, config: &DoorBuilder) {
        // SAFETY: Startup holds the exclusive claim. LoadIconW returns a
        // shared icon valid for the lifetime of the executable.
        unsafe {
            (*ptr).od_prog_copyright = self.copyright;
            self.legacy.install(ptr, &config.legacy);
            #[cfg(windows)]
            if let Some(options) = &config.window {
                use crate::WindowShow;
                (*ptr).od_app_icon = self.icon;
                (*ptr).od_cmd_show = match options.show {
                    WindowShow::Default => 0,
                    WindowShow::Minimized => 2,
                    WindowShow::Command(n) => n,
                };
            }
        }
    }
}

#[cfg(windows)]
fn load_icon(icon: Option<&crate::WindowIcon>) -> Result<sys::HICON> {
    use crate::WindowIcon;
    use std::{ffi::c_void, ptr};
    #[link(name = "user32")]
    extern "system" {
        fn LoadIconW(instance: *mut c_void, name: *const u16) -> sys::HICON;
    }
    #[link(name = "kernel32")]
    extern "system" {
        fn GetModuleHandleW(name: *const u16) -> *mut c_void;
    }
    let Some(icon) = icon else {
        return Ok(ptr::null_mut());
    };
    let wide: Vec<u16>;
    let mut module = ptr::null_mut();
    let resource = match icon {
        WindowIcon::Resource(0) => return Err(Error::InvalidParameter("icon identifier")),
        WindowIcon::Resource(_) | WindowIcon::NamedResource(_) => {
            // SAFETY: NULL selects the current executable without a new reference.
            module = unsafe { GetModuleHandleW(ptr::null()) };
            if module.is_null() {
                return Err(std::io::Error::last_os_error().into());
            }
            match icon {
                WindowIcon::Resource(id) => usize::from(*id) as *const u16,
                WindowIcon::NamedResource(name) => {
                    if name.is_empty() || name.contains('\0') {
                        return Err(Error::InvalidParameter("icon name"));
                    }
                    wide = name.encode_utf16().chain([0]).collect();
                    wide.as_ptr()
                }
                _ => unreachable!(),
            }
        }
        system => {
            let id: usize = match system {
                WindowIcon::Application => 32512,
                WindowIcon::Error => 32513,
                WindowIcon::Question => 32514,
                WindowIcon::Warning => 32515,
                WindowIcon::Information => 32516,
                WindowIcon::Shield => 32518,
                _ => unreachable!(),
            };
            id as *const u16
        }
    };
    // SAFETY: Resource names live through this call. Small integers use the
    // MAKEINTRESOURCE convention. Shared icons must never be destroyed.
    let handle = unsafe { LoadIconW(module, resource) };
    if handle.is_null() {
        return Err(std::io::Error::last_os_error().into());
    }
    Ok(handle)
}

impl Session {
    pub(crate) fn program_info(&mut self) -> Result<ProgramInfo> {
        let errors = self.errors;
        // SAFETY: Copy each bounded array during exclusive session access.
        self.call(|ptr| unsafe {
            Ok(ProgramInfo {
                name: text::field(&(*ptr).od_prog_name, false, errors)?,
                version: text::field(&(*ptr).od_prog_version, false, errors)?,
                copyright: text::field(&(*ptr).od_prog_copyright, false, errors)?,
            })
        })?
    }

    pub(crate) fn legacy(&mut self) -> Result<LegacySettings> {
        let errors = self.errors;
        // SAFETY: Only by-value reads during exclusive session access.
        self.call(|ptr| unsafe {
            let path = path_field(&(*ptr).od_swapping_path)?;
            let swap_path = (!path.as_os_str().is_empty()).then_some(path);
            Ok(LegacySettings {
                registration_name: text::field(&(*ptr).od_reg_name, false, errors)?,
                registration_key: (*ptr).od_reg_key,
                no_copyright: (*ptr).od_nocopyright != 0,
                max_key_latency: Duration::from_millis((*ptr).od_max_key_latency.into()),
                swapping_disabled: (*ptr).od_swapping_disable != 0,
                no_ems: (*ptr).od_swapping_noems != 0,
                swap_path,
            })
        })?
    }

    pub(crate) fn set_legacy(&mut self, settings: &LegacySettings) -> Result<()> {
        let prepared = Legacy::prepare(settings, self.errors)?;
        // SAFETY: Validated fixed buffers are installed under exclusive access.
        self.call(|ptr| unsafe { prepared.install(ptr, settings) })
    }

    pub(crate) fn window_options(&mut self) -> Result<WindowOptions> {
        #[cfg(unix)]
        return Err(Error::Unsupported("Windows frame"));
        #[cfg(windows)]
        {
            use crate::WindowShow;
            // SAFETY: Copy the startup command and identify our shared icon.
            let (show, has_icon) =
                self.call(|ptr| unsafe { ((*ptr).od_cmd_show, !(*ptr).od_app_icon.is_null()) })?;
            Ok(WindowOptions {
                show: match show {
                    0 => WindowShow::Default,
                    2 => WindowShow::Minimized,
                    n => WindowShow::Command(n),
                },
                icon: if has_icon {
                    self.window_icon.clone()
                } else {
                    None
                },
            })
        }
    }
}

fn path_field(value: &[c_char]) -> Result<std::path::PathBuf> {
    let bytes: Vec<_> = value
        .iter()
        .take_while(|&&b| b != 0)
        .map(|&b| b as u8)
        .collect();
    #[cfg(unix)]
    {
        use std::os::unix::ffi::OsStringExt;
        Ok(std::ffi::OsString::from_vec(bytes).into())
    }
    #[cfg(windows)]
    {
        if !bytes.is_ascii() {
            return Err(Error::Encoding);
        }
        Ok(String::from_utf8(bytes)
            .map_err(|_| Error::Encoding)?
            .into())
    }
}

impl Session {
    pub(crate) fn launch_settings(&mut self) -> Result<crate::LaunchSettings> {
        // SAFETY: The getter copies at most the queried byte count into our
        // owned buffer. The remaining packed fields are copied by value.
        self.call(|ptr| unsafe {
            let size = sys::od_get_dropfile_path(std::ptr::null_mut(), 0);
            let mut bytes = vec![0; size];
            if size == 0 || sys::od_get_dropfile_path(bytes.as_mut_ptr(), size) != size {
                return Err(Error::SessionEnded);
            }
            let path = path_field(&bytes)?;
            let minutes = (*ptr).od_maxtime;
            Ok(crate::LaunchSettings {
                drop_file: (!path.as_os_str().is_empty()).then_some(path),
                log_file: path_field(&(*ptr).od_logfile_name)?,
                max_time: (minutes != 0).then(|| Duration::from_secs(u64::from(minutes) * 60)),
                force_local: (*ptr).od_force_local != 0,
                silent: (*ptr).od_silent_mode != 0,
            })
        })?
    }
    pub(crate) fn take_diagnostic(&mut self) -> Result<Option<i16>> {
        // SAFETY: Exclusive session access, no intervening library calls.
        self.call(|ptr| unsafe {
            let code = (*ptr).od_error;
            (*ptr).od_error = 0;
            (code != 0).then_some(code)
        })
    }
    pub(crate) fn set_encoding(&mut self, encoding: crate::Encoding) -> Result<()> {
        self.decoder.require_idle()?;
        // SAFETY: No pending input depends on the old encoding.
        self.call(|ptr| unsafe {
            (*ptr).od_cp437_to_utf8_out = (encoding == crate::Encoding::Utf8).into()
        })
    }
}
