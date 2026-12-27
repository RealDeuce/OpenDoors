use crate::{callbacks::*, values::*};
use opendoors::{self as od, DoorBuilder};
use pyo3::{
    exceptions::*,
    prelude::*,
    types::{PyBool, PyDict},
};
use std::{ffi::OsString, fs::File, net::TcpStream, path::PathBuf};

pub type Defaults = (
    bool,
    bool,
    Option<PathBuf>,
    Option<u16>,
    u16,
    Option<String>,
);

fn binary(value: &str) -> PyResult<od::TelnetBinary> {
    match value {
        "none" => Ok(od::TelnetBinary::None),
        "rx" => Ok(od::TelnetBinary::Receive),
        "tx" => Ok(od::TelnetBinary::Transmit),
        "both" => Ok(od::TelnetBinary::Both),
        _ => Err(invalid("telnet_binary")),
    }
}

// Direct constructor arguments are defaults, never synthetic CLI flags.
pub fn defaults(mut b: DoorBuilder, values: Defaults) -> PyResult<DoorBuilder> {
    let (local, silent, path, node, minutes, fallback) = values;
    if local {
        b = b.local()
    }
    if silent {
        b = b.silent()
    }
    if let Some(path) = path {
        b = b.drop_file(path)
    }
    if let Some(node) = node {
        b = b.node(node)
    }
    if let Some(mode) = fallback {
        b = b.telnet_binary_fallback(binary(&mode)?)
    }
    Ok(b.max_time(std::time::Duration::from_secs(u64::from(minutes) * 60)))
}

fn overrides(v: &Value<'_>) -> PyResult<od::LaunchOverrides> {
    let mut o = od::LaunchOverrides::default();
    o.username = field(v, "username")?;
    o.location = field(v, "location")?;
    o.bbs_name = field(v, "bbs_name")?;
    o.security = field(v, "security")?;
    o.time_left = field(v, "time_left")?;
    o.max_time = field(v, "max_time")?;
    o.columns = field(v, "columns")?;
    o.rows = field(v, "rows")?;
    o.graphics = field(v, "graphics")?;
    o.node = field(v, "node")?;
    o.silent = field(v, "silent")?;
    o.encoding = field(v, "encoding")?;
    o.local = field(v, "local")?;
    o.drop_file = field(v, "drop")?;
    if let Some(mode) = field::<Option<String>>(v, "telnet_binary")? {
        o.telnet_binary = Some(binary(&mode)?);
    }
    let stream = v.getattr("socket")?;
    if !stream.is_none() {
        o.socket = Some(socket(&stream)?);
    }
    let handle = v.getattr("serial_handle")?;
    if !handle.is_none() {
        o.serial_handle = Some(device(&handle)?);
    }
    Ok(o)
}

pub fn configure(
    mut b: DoorBuilder,
    opts: &Bound<'_, PyDict>,
    errors: &Errors,
) -> PyResult<DoorBuilder> {
    macro_rules! option {
        ($($k:ident : $t:ty),+ $(,)?) => {
            $(if let Some(v) = opts.get_item(stringify!($k))? {
                b = b.$k(<$t>::read(&v)?);
            })+
        }
    }
    option!(
        copyright: String, legacy: od::LegacySettings, window: od::WindowOptions,
        serial: od::SerialOptions, port: u8, baud: u32, connect_speed: u32, eight_bit: bool,
        disable_dtr_command: String, inactivity: od::Inactivity, input_capacity: u16,
        graphics: od::Graphics, session_policy: od::SessionPolicy, exit_policy: od::ExitPolicy,
        wildcat_companions: bool, drop_file_writeback: bool, initial_rip_clear: bool,
        logging_enabled: bool, deferred_log_file: PathBuf, display_style: od::DisplayStyle,
        native_help: String, win_main_args: Vec<u8>, multiple_personalities: bool,
    );
    if let Some(v) = opts.get_item("local_stdio")? {
        let enabled = bool::read(&v)?;
        #[cfg(unix)]
        {
            b = b.local_stdio(enabled);
        }
        #[cfg(not(unix))]
        if enabled {
            return Err(crate::Unsupported::new_err("local_stdio requires Unix"));
        }
    }
    if let Some(v) = opts.get_item("eof_policy")? {
        let policy = match v.extract::<&str>()? {
            "connection_default" => od::EofPolicy::ConnectionDefault,
            "disconnect" => od::EofPolicy::Disconnect,
            _ => return Err(invalid("eof_policy")),
        };
        #[cfg(unix)]
        {
            b = b.eof_policy(policy);
        }
        #[cfg(not(unix))]
        if policy == od::EofPolicy::Disconnect {
            return Err(crate::Unsupported::new_err("eof_policy requires Unix"));
        }
    }
    if let Some(v) = opts.get_item("host_managed_sighup")? {
        let enabled = bool::read(&v)?;
        #[cfg(unix)]
        {
            b = b.host_managed_sighup(enabled);
        }
        #[cfg(not(unix))]
        if enabled {
            return Err(crate::Unsupported::new_err("SIGHUP requires Unix"));
        }
    }
    if let Some(v) = opts.get_item("default_personality")? {
        b = b.default_personality(v.extract::<&str>()?.into());
    }
    if let Some(v) = opts.get_item("config_file")? {
        if v.is_instance_of::<PyBool>() {
            if v.extract::<bool>()? {
                b = b.config_file(od::ConfigFile::Default)
            }
        } else {
            b = b.config_file(od::ConfigFile::Required(v.extract()?))
        }
    }
    macro_rules! mapping {
        ($name:literal,$method:ident,$t:ty) => {
            if let Some(v) = opts.get_item($name)? {
                for pair in v.call_method0("items")?.try_iter()? {
                    let (k, s) = pair?.extract::<(Value<'_>, String)>()?;
                    b = b.$method(<$t>::read(&k)?, s);
                }
            }
        };
    }
    mapping!("config_keywords", config_keyword, od::ConfigKeyword);
    mapping!("custom_lines", custom_line, od::CustomLine);
    mapping!("color_names", color_name, od::ColorWord);
    mapping!("prompts", prompt, od::Prompt);
    if let Some(v) = opts.get_item("features")? {
        for pair in v.call_method0("items")?.try_iter()? {
            let (key, enabled) = pair?.extract::<(Value<'_>, bool)>()?;
            let key = od::Feature::read(&key)?;
            b = if enabled {
                b.enable(key)
            } else {
                b.disable(key)
            };
        }
    }
    if let Some(v) = opts.get_item("personalities")? {
        for item in v.try_iter()? {
            let item = item?;
            let handler = item.getattr("handler")?;
            if !handler.is_callable() {
                return Err(PyTypeError::new_err("expected personality handler"));
            }
            b = b.add_personality(
                field::<String>(&item, "name")?,
                field::<u8>(&item, "top")?..=field(&item, "bottom")?,
                personality(handler.unbind(), errors.clone()),
            );
        }
    }
    if let Some(f) = callback(opts, "on_config_line")? {
        let e = errors.clone();
        b = b.on_config_line(move |k, v| e.run((), |py| f.call1(py, (k, v)).map(drop)));
    }
    if let Some(f) = callback(opts, "on_native_option")? {
        let e = errors.clone();
        b = b.on_native_option(move |k, v| e.run((), |py| f.call1(py, (k, v)).map(drop)));
    }
    if let Some(f) = callback(opts, "on_native_flag")? {
        let e = errors.clone();
        b = b.on_native_flag(move |k| e.run(false, |py| f.call1(py, (k,))?.extract::<bool>(py)));
    }
    if let Some(f) = callback(opts, "on_native_help")? {
        b = b.on_native_help(signal(f, errors.clone()));
    }
    if let Some(v) = opts.get_item("native_args")? {
        b = b.native_args(v.extract::<Vec<OsString>>()?)
    }
    if let Some(v) = opts.get_item("native_byte_args")? {
        b = b.native_byte_args(v.extract::<Vec<Vec<u8>>>()?)
    }
    if let Some(v) = opts.get_item("socket")? {
        b = b.socket(socket(&v)?)
    }
    if let Some(v) = opts.get_item("serial_handle")? {
        b = b.serial_handle(device(&v)?)
    }
    if let Some(v) = opts.get_item("overrides")? {
        b = b.overrides(overrides(&v)?);
    }
    Ok(b.hooks(hooks(opts, errors)?))
}

// Duplicate rather than adopt the application's live descriptor. The
// caller retains the original and may close it after context entry.
#[cfg(unix)]
fn device(obj: &Value<'_>) -> PyResult<File> {
    use std::os::fd::FromRawFd;
    let py = obj.py();
    let fd = py
        .import("os")?
        .call_method1("dup", (obj.call_method0("fileno")?,))?
        .extract()?;
    // SAFETY: os.dup returned a fresh owned descriptor.
    Ok(unsafe { File::from_raw_fd(fd) })
}
#[cfg(unix)]
fn socket(obj: &Value<'_>) -> PyResult<TcpStream> {
    use std::os::fd::OwnedFd;
    Ok(TcpStream::from(OwnedFd::from(device(obj)?)))
}
#[cfg(windows)]
fn socket(obj: &Value<'_>) -> PyResult<TcpStream> {
    use std::os::windows::io::FromRawSocket;
    let dup = obj
        .py()
        .import("socket")?
        .call_method1("dup", (obj.call_method0("fileno")?,))?
        .extract()?;
    // SAFETY: socket.dup returns an owned Windows socket.
    Ok(unsafe { TcpStream::from_raw_socket(dup) })
}
#[cfg(windows)]
fn device(obj: &Value<'_>) -> PyResult<File> {
    use std::os::windows::io::FromRawHandle;
    let py = obj.py();
    let h = py
        .import("msvcrt")?
        .call_method1("get_osfhandle", (obj.call_method0("fileno")?,))?;
    let api = py.import("_winapi")?;
    let proc = api.call_method0("GetCurrentProcess")?;
    let copy = api
        .call_method1(
            "DuplicateHandle",
            (
                &proc,
                h,
                &proc,
                0,
                false,
                api.getattr("DUPLICATE_SAME_ACCESS")?,
            ),
        )?
        .extract::<usize>()?;
    // SAFETY: DuplicateHandle returned a distinct owned device handle.
    Ok(unsafe { File::from_raw_handle(copy as _) })
}
