use super::{failure, sys, Session};
use crate::{Error, Program, Result};
use std::ffi::{c_char, CStr, CString, OsStr};
use std::ptr;

struct Arguments(*mut *mut c_char);

impl Drop for Arguments {
    fn drop(&mut self) {
        // SAFETY: This is the one owning pointer returned by the native
        // splitter. All strings have been copied out before release.
        unsafe { sys::od_free_split_cmd_line(self.0) }
    }
}

fn split(command: &[u8]) -> Result<Vec<Vec<u8>>> {
    // Unix puts an empty argv[0] in the result. For an empty tail the
    // native copy of the tail would not be reachable through argv[1].
    #[cfg(unix)]
    if command.is_empty() {
        return Ok(vec![Vec::new()]);
    }
    let text = CString::new(command).map_err(|_| Error::InvalidParameter("command line"))?;
    let mut count = 0;
    // SAFETY: Both call sites hold the process claim. The terminated
    // string and distinct count slot live through the call.
    let args = unsafe { sys::od_split_cmd_line(text.as_ptr(), &mut count) };
    if args.is_null() {
        return Err(Error::Native {
            operation: "split command line",
            code: sys::ERR_MEMORY as i32,
        });
    }
    let owned = Arguments(args);
    // SAFETY: V6 provides count initialized, non-null pointers to
    // terminated byte strings, alive until the guard is dropped.
    let values = unsafe { std::slice::from_raw_parts(owned.0, count as usize) };
    Ok(values
        .iter()
        .map(|&value| {
            // SAFETY: Each element is a live string as described above.
            unsafe { CStr::from_ptr(value).to_bytes().to_owned() }
        })
        .collect())
}

pub(crate) fn split_before_init(command: &[u8]) -> Result<Vec<Vec<u8>>> {
    sys::try_with_preinit(|| split(command)).ok_or(Error::AlreadyInitialized)?
}

fn native(value: &OsStr) -> Result<CString> {
    let bytes = value.as_encoded_bytes();
    if cfg!(windows) && !bytes.is_ascii() {
        return Err(Error::Encoding);
    }
    CString::new(bytes).map_err(|_| Error::InvalidParameter("program argument"))
}

fn pointers(values: &[CString]) -> Vec<*const c_char> {
    values
        .iter()
        .map(|v| v.as_ptr())
        .chain([ptr::null()])
        .collect()
}

impl Session {
    pub(crate) fn split_command_line(&mut self, command: &[u8]) -> Result<Vec<Vec<u8>>> {
        self.call(|_| split(command))?
    }

    pub(crate) fn spawn_freeze_time(&mut self) -> Result<bool> {
        // SAFETY: Copy the live scalar by value.
        self.call(|ptr| unsafe { (*ptr).od_spawn_freeze_time != 0 })
    }

    pub(crate) fn set_spawn_freeze_time(&mut self, enabled: bool) -> Result<()> {
        // SAFETY: Exclusive owner of this live setting.
        self.call(|ptr| unsafe { (*ptr).od_spawn_freeze_time = enabled.into() })
    }

    pub(crate) fn command_line(&mut self, command: &OsStr) -> Result<()> {
        let command = native(command)?;
        #[cfg(windows)]
        {
            self.decoder.require_idle()?;
            self.decoder.after_cr = [false; 2];
        }
        // SAFETY: Trusted shell or preformatted command text remains
        // terminated and live until the native wait returns.
        self.boolean("run command", || unsafe { sys::od_spawn(command.as_ptr()) })
    }

    pub(crate) fn program(&mut self, program: &Program, wait: bool) -> Result<i16> {
        if program.path.is_empty() {
            return Err(Error::InvalidParameter("program path"));
        }
        let path = native(&program.path)?;
        let arguments = std::iter::once(program.name.as_ref().unwrap_or(&program.path))
            .chain(&program.arguments)
            .map(|arg| native(arg))
            .collect::<Result<Vec<_>>>()?;
        let argv = pointers(&arguments);
        let variables = program
            .environment
            .as_ref()
            .map(|pairs| {
                pairs
                    .iter()
                    .map(|(key, value)| {
                        if key.is_empty() || key.as_encoded_bytes().contains(&b'=') {
                            return Err(Error::InvalidParameter("environment name"));
                        }
                        let mut pair = key.clone();
                        pair.push("=");
                        pair.push(value);
                        native(&pair)
                    })
                    .collect::<Result<Vec<_>>>()
            })
            .transpose()?;
        let env = variables.as_ref().map(|items| pointers(items));
        let envp = env.as_ref().map_or(ptr::null(), |values| values.as_ptr());
        let mode = if wait {
            self.decoder.require_idle()?;
            self.decoder.after_cr = [false; 2];
            sys::P_WAIT
        } else {
            sys::P_NOWAIT
        };
        // SAFETY: Every string is terminated. Both pointer vectors have
        // trailing nulls and remain alive until V6 has copied the arguments.
        let (status, code) = self.call(|ptr| unsafe {
            (*ptr).od_error = 0;
            let status = sys::od_spawnvpe(mode as i16, path.as_ptr(), argv.as_ptr(), envp);
            (status, (*ptr).od_error)
        })?;
        if status != -1 {
            return Ok(status);
        }
        if code != 0 {
            return Err(failure("launch program", code));
        }
        #[cfg(unix)]
        return Err(Error::Io(std::io::Error::last_os_error()));
        #[cfg(windows)]
        Err(Error::Io(std::io::Error::other("native launch failed")))
    }
}
