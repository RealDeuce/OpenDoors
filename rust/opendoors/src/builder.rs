use crate::{backend, Door, Encoding, EncodingErrors, Error, Inactivity, Result, TelnetBinary};
use std::{ffi::OsString, path::PathBuf, time::Duration};

/// The portable launch options accepted by [DoorBuilder::args].
pub const USAGE: &str = concat!(
    "[-l|--local] [-d|--drop PATH] [-n|--node NUMBER] [-t|--time MINUTES] [--silent] ",
    "[--username NAME] [--time-left MINUTES] [--security LEVEL] [--location CITY] ",
    "[--columns COUNT] [--rows COUNT] ",
    "[--graphics off|ansi|avatar|rip] [--bbs-name NAME] [--handle ID | --socket ID] [--cp437-utf8] ",
    "[--telnet-binary none|rx|tx|both] [-h|--help]"
);

/// A complete terminal protocol selection for the current session.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum GraphicsMode {
    /// Disable ANSI, AVATAR and RIP without changing the character encoding.
    Off,
    /// ANSI commands only.
    Ansi,
    /// AVATAR commands with ANSI support.
    Avatar,
    /// RIP commands with ANSI support.
    Rip,
}

/// Explicit launcher choices. Unset fields inherit portable flags, then the
/// selected caller record. An owned connection may accompany a drop file.
#[derive(Default, Debug)]
#[non_exhaustive]
pub struct LaunchOverrides {
    /// Caller name.
    pub username: Option<String>,
    /// Caller location.
    pub location: Option<String>,
    /// System name.
    pub bbs_name: Option<String>,
    /// Numeric access level.
    pub security: Option<u16>,
    /// Whole-minute restriction on remaining caller time.
    pub time_left: Option<Duration>,
    /// Door time cap. Zero removes the door cap.
    pub max_time: Option<Duration>,
    /// Reported terminal width in columns (1 through 65535).
    pub columns: Option<u16>,
    /// Reported terminal height in rows (1 through 65535).
    pub rows: Option<u16>,
    /// Override all three graphics capabilities together.
    pub graphics: Option<GraphicsMode>,
    /// Select wire encoding.
    pub encoding: Option<Encoding>,
    /// Inherited Telnet binary fallback.
    pub telnet_binary: Option<TelnetBinary>,
    /// Explicit file or directory.
    pub drop_file: Option<PathBuf>,
    /// Node for discovery and play. Zero requests local operation and becomes one for remote connections.
    pub node: Option<u16>,
    /// Bypass launcher records.
    pub local: bool,
    /// Suppress local presentation.
    pub silent: Option<bool>,
    /// Connected raw socket to adopt.
    pub socket: Option<std::net::TcpStream>,
    /// Borrow the file's native handle until shutdown.
    pub serial_handle: Option<std::fs::File>,
    pub(crate) inherited: Option<(usize, bool)>,
}

/// Settings accumulated before the one native initialization attempt.
#[derive(Default, Debug)]
#[must_use]
pub struct DoorBuilder {
    pub(crate) record: Option<crate::DropRecord>,
    pub(crate) launcher: LaunchOverrides,
    explicit: LaunchOverrides,
    pub(crate) override_endpoint: bool,
    pub(crate) command_line: crate::native_args::CommandLine,
    pub(crate) configuration: crate::configuration::Configuration,
    pub(crate) legacy: crate::LegacySettings,
    pub(crate) copyright: String,
    pub(crate) window: Option<crate::WindowOptions>,
    pub(crate) serial: crate::SerialOptions,
    pub(crate) endpoint: Option<crate::communications::Endpoint>,
    pub(crate) dtr_command: String,
    pub(crate) prompts: Vec<(crate::Prompt, String)>,
    pub(crate) mps: bool,
    pub(crate) personality: Option<crate::Personality>,
    pub(crate) personalities: Vec<crate::console::Definition>,
    pub(crate) hooks: crate::Hooks,
    #[cfg(unix)]
    pub(crate) host_managed_sighup: bool,
    pub(crate) wildcat_companions: Option<bool>,
    pub(crate) drop_file_writeback: Option<bool>,
    pub(crate) initial_rip_clear: Option<bool>,
    #[cfg(unix)]
    pub(crate) local_stdio: Option<bool>,
    #[cfg(unix)]
    pub(crate) disconnect_on_eof: bool,
    pub(crate) features: Vec<(crate::Feature, bool)>,
    pub(crate) exit: crate::ExitPolicy,
    pub(crate) capacity: Option<u16>,
    pub(crate) policy: Option<crate::SessionPolicy>,
    pub(crate) graphics: Option<crate::Graphics>,
    pub(crate) log_disabled: bool,
    pub(crate) style: Option<crate::DisplayStyle>,
    pub(crate) program: Option<(String, String)>,
    pub(crate) drop_file: Option<PathBuf>,
    pub(crate) color_names: [Option<String>; 12],
    pub(crate) port: Option<u8>,
    pub(crate) baud: u32,
    pub(crate) connect_speed: u32,
    pub(crate) eight_bit: Option<bool>,
    pub(crate) node: Option<u16>,
    pub(crate) max_time: Duration,
    pub(crate) inactivity: Option<Inactivity>,
    pub(crate) encoding: Option<Encoding>,
    pub(crate) encoding_errors: EncodingErrors,
    pub(crate) local: bool,
    pub(crate) silent: bool,
    pub(crate) defer_log: bool,
    pub(crate) log_file: Option<PathBuf>,
    pub(crate) registry: Option<PathBuf>,
    pub(crate) notifications: bool,
    pub(crate) telnet_binary: Option<TelnetBinary>,
}

impl DoorBuilder {
    /// Probe a numeric handle before startup without adopting it. A failed
    /// query, device or datagram socket returns false. This does not establish
    /// connection state, ownership or the safety of using inherited handles.
    pub fn is_stream_socket(handle: usize) -> bool {
        backend::is_stream_socket(handle)
    }

    /// Initialize from this inspected record instead of discovering a file.
    /// Session overrides still apply after its original values.
    pub fn drop_record(mut self, record: crate::DropRecord) -> Self {
        self.record = Some(record);
        self
    }

    /// Leave SIGHUP delivery to the host. Set before initialization and report
    /// stdio disconnects through [Door::notify_hangup].
    #[cfg(unix)]
    pub fn host_managed_sighup(mut self, enabled: bool) -> Self {
        self.host_managed_sighup = enabled;
        self
    }

    /// Run locally without reading or rewriting a BBS drop file.
    /// On Unix, UTF-8 locales enable UTF-8 output unless [Self::encoding]
    /// explicitly selects the connection encoding.
    pub fn local(mut self) -> Self {
        self.endpoint = None;
        self.local = true;
        self.drop_file = None;
        self
    }

    /// Suppress local presentation and the local name prompt.
    pub fn silent(mut self) -> Self {
        self.silent = true;
        self
    }

    /// Set the program name and version. Each must fit 39 CP437 bytes in V6.
    pub fn program(mut self, name: impl Into<String>, version: impl Into<String>) -> Self {
        self.program = Some((name.into(), version.into()));
        self
    }

    /// Set a native file or directory path for drop-file discovery.
    /// The launcher's BBSDEV_DRP environment variable takes precedence.
    pub fn drop_file(mut self, path: impl Into<PathBuf>) -> Self {
        self.endpoint = None;
        self.local = false;
        self.drop_file = Some(path.into());
        self
    }

    /// Zero requests local operation and becomes one for remote connections.
    /// TASK, SBBSNNUM or the BBS record can override a nonzero default.
    pub fn node(mut self, node: u16) -> Self {
        self.node = Some(node);
        self
    }

    /// Select a zero-based serial port before drop-file processing. Zero
    /// explicitly selects COM1, even if a record names a different port.
    pub fn port(mut self, port: u8) -> Self {
        self.port = Some(port);
        self
    }

    /// Supply a locked line rate. Zero leaves the choice to OpenDoors.
    /// V6 reserves 1 for stdio and other transports without a serial rate.
    pub fn baud(mut self, rate: u32) -> Self {
        self.baud = rate;
        self
    }

    /// Set the initial peer rate for display and modem-speed simulation.
    /// A drop file may replace it. Zero defaults to the line rate.
    pub fn connect_speed(mut self, rate: u32) -> Self {
        self.connect_speed = rate;
        self
    }

    /// Default character framing. Drop files can override this. Independent
    /// of text encoding and Telnet BINARY negotiation.
    pub fn eight_bit(mut self, enabled: bool) -> Self {
        self.eight_bit = Some(enabled);
        self
    }

    /// Limit the session to 1–1440 whole minutes, or zero for no cap.
    /// An earlier BBS deadline takes precedence.
    pub fn max_time(mut self, time: Duration) -> Self {
        self.max_time = time;
        self
    }

    /// Set both inactivity intervals after native initialization.
    pub fn inactivity(mut self, policy: Inactivity) -> Self {
        self.inactivity = Some(policy);
        self
    }

    /// Use the standard ten-second warning for limits longer than ten seconds.
    pub fn inactivity_timeout(self, limit: Duration) -> Self {
        let warning = if limit > Duration::from_secs(10) {
            Duration::from_secs(10)
        } else {
            Duration::ZERO
        };
        self.inactivity(Inactivity::new(limit, warning))
    }

    /// Select the default wire encoding. This overrides Unix locale detection.
    /// An explicit BBSDEV record wins in launcher mode.
    pub fn encoding(mut self, encoding: Encoding) -> Self {
        self.encoding = Some(encoding);
        self
    }

    /// Choose how text conversion handles invalid input and unrepresentable characters. Defaults to strict conversion.
    pub fn encoding_errors(mut self, policy: EncodingErrors) -> Self {
        self.encoding_errors = policy;
        self
    }

    /// Parse process arguments after `argv[0]`. Help returns [Error::HelpRequested].
    pub fn parse_args(self) -> Result<Self> {
        self.args(std::env::args_os().skip(1))
    }

    /// Supply application overrides. These take priority even when args()
    /// follows this call. Repeated calls replace the application choices.
    pub fn overrides(mut self, values: LaunchOverrides) -> Self {
        self.explicit = values;
        self
    }

    pub(crate) fn resolve(mut self) -> Result<Self> {
        use crate::communications::Endpoint;
        let v = &mut self.launcher;
        let o = std::mem::take(&mut self.explicit);
        let endpoint = match (o.socket, o.serial_handle) {
            (Some(_), Some(_)) => return Err(Error::InvalidParameter("conflicting connections")),
            (Some(s), None) => Some(Endpoint::Socket(s)),
            (None, Some(f)) => Some(Endpoint::Device(f)),
            _ => None,
        };
        if o.local {
            if endpoint.is_some() || o.drop_file.is_some() {
                return Err(Error::InvalidParameter("conflicting node and connection"));
            }
            v.local = true;
            v.drop_file = None;
            v.inherited = None;
        } else if endpoint.is_some() || o.drop_file.is_some() {
            v.local = false;
        }
        v.username = o.username.or(v.username.take());
        v.location = o.location.or(v.location.take());
        v.bbs_name = o.bbs_name.or(v.bbs_name.take());
        v.security = o.security.or(v.security);
        v.columns = o.columns.or(v.columns);
        v.rows = o.rows.or(v.rows);
        if v.columns == Some(0) || v.rows == Some(0) {
            return Err(Error::InvalidParameter("terminal dimensions"));
        }
        v.graphics = o.graphics.or(v.graphics);
        v.time_left = o.time_left.or(v.time_left);
        v.max_time = o.max_time.or(v.max_time);
        v.node = o.node.or(v.node);
        v.silent = o.silent.or(v.silent);
        v.encoding = o.encoding.or(v.encoding);
        v.telnet_binary = o.telnet_binary.or(v.telnet_binary);
        v.drop_file = o.drop_file.or(v.drop_file.take());

        if v.local {
            self.drop_file = None;
            self.endpoint = None;
            self.local = true;
        } else if v.drop_file.is_some() || endpoint.is_some() || v.inherited.is_some() {
            self.local = false;
            if self.node == Some(0) {
                self.node = None;
            }
        }
        if let Some(path) = &v.drop_file {
            self.drop_file = Some(path.clone());
            self.endpoint = None;
        }
        if endpoint.is_some() {
            v.inherited = None;
            self.endpoint = endpoint;
            self.override_endpoint = true;
            self.local = false;
        } else if v.inherited.is_some() {
            self.local = false;
            self.endpoint = None;
        }
        self.node = v.node.or(self.node);
        if self.node == Some(0) {
            if self.endpoint.is_some() || v.inherited.is_some() {
                self.node = Some(1);
            } else {
                // A supplied file may resolve node zero to a remote caller.
                self.local = self.drop_file.is_none();
                v.drop_file.clone_from(&self.drop_file);
            }
            v.node = self.node;
        }
        if self.record.is_some() && v.local {
            return Err(Error::InvalidParameter("conflicting drop record"));
        }
        if self.record.is_some() {
            self.local = false;
        }
        #[cfg(unix)]
        if self.local_stdio == Some(true) {
            let method = self.record.as_ref().map(crate::DropRecord::transport);
            if method.is_none()
                && self.endpoint.is_none()
                && v.inherited.is_none()
                && (!self.local || self.drop_file.is_some())
                && !backend::SavedCaller::local_stdio_compatible(
                    self.drop_file.as_deref(),
                    v.drop_file.is_some(),
                )?
            {
                return Err(Error::InvalidParameter("local stdio with socket transport"));
            }
            if matches!(self.endpoint, Some(Endpoint::Socket(_)))
                || matches!(v.inherited, Some((_, true)))
                || (self.endpoint.is_none()
                    && v.inherited.is_none()
                    && matches!(
                        method,
                        Some(crate::DropTransport::Telnet | crate::DropTransport::Socket)
                    ))
            {
                return Err(Error::InvalidParameter("local stdio with socket transport"));
            }
        }
        self.silent = v.silent.unwrap_or(self.silent);
        self.encoding = v.encoding.or(self.encoding);
        self.max_time = v.max_time.unwrap_or(self.max_time);
        Ok(self)
    }

    /// Parse portable arguments without invoking the exiting V6 parser.
    /// The last setting wins, including the choice of local mode or drop file.
    /// Only accept trusted launcher arguments. Supply a dedicated inherited
    /// socket that the native library may close, or a borrowed device handle.
    pub fn args<I, S>(mut self, args: I) -> Result<Self>
    where
        I: IntoIterator<Item = S>,
        S: Into<OsString>,
    {
        let mut args = args.into_iter().map(Into::into);
        while let Some(option) = args.next() {
            let mut value = || {
                args.next()
                    .filter(|s| !s.is_empty())
                    .ok_or(Error::InvalidParameter("option value"))
            };
            self = match option.to_str() {
                Some("--help" | "-h") => return Err(Error::HelpRequested),
                Some("--local" | "-l") => {
                    self.launcher.local = true;
                    self.launcher.drop_file = None;
                    self
                }
                Some("--telnet-binary") => {
                    let mode = value()?;
                    let mode = mode
                        .to_str()
                        .ok_or(Error::InvalidParameter("Telnet BINARY mode"))?;
                    self.launcher.telnet_binary = Some(match mode.to_ascii_lowercase().as_str() {
                        "none" => TelnetBinary::None,
                        "rx" => TelnetBinary::Receive,
                        "tx" => TelnetBinary::Transmit,
                        "both" => TelnetBinary::Both,
                        _ => return Err(Error::InvalidParameter("Telnet BINARY mode")),
                    });
                    self
                }
                Some("--silent") => {
                    self.launcher.silent = Some(true);
                    self
                }
                Some("--cp437-utf8") => {
                    self.launcher.encoding = Some(Encoding::Utf8);
                    self
                }
                Some("--username" | "--location" | "--bbs-name") => {
                    let text = value()?.into_string().map_err(|_| Error::Encoding)?;
                    match option.to_str() {
                        Some("--username") => self.launcher.username = Some(text),
                        Some("--location") => self.launcher.location = Some(text),
                        _ => self.launcher.bbs_name = Some(text),
                    }
                    self
                }
                Some("--time-left") => {
                    self.launcher.time_left = Some(Duration::from_secs(
                        60 * u64::from(number(value()?, 0, i16::MAX as u16)?),
                    ));
                    self
                }
                Some("--security") => {
                    self.launcher.security = Some(number(value()?, 0, u16::MAX)?);
                    self
                }
                Some("--columns") => {
                    self.launcher.columns = Some(number(value()?, 1, u16::MAX)?);
                    self
                }
                Some("--rows") => {
                    self.launcher.rows = Some(number(value()?, 1, u16::MAX)?);
                    self
                }
                Some("--graphics") => {
                    self.launcher.graphics = Some(match value()?.to_str() {
                        Some("off") => GraphicsMode::Off,
                        Some("ansi") => GraphicsMode::Ansi,
                        Some("avatar") => GraphicsMode::Avatar,
                        Some("rip") => GraphicsMode::Rip,
                        _ => return Err(Error::InvalidParameter("graphics")),
                    });
                    self
                }
                Some("--handle" | "--socket") => {
                    let socket = option == "--socket";
                    let id = value()?
                        .to_str()
                        .filter(|s| s.bytes().all(|b| b.is_ascii_digit()))
                        .and_then(|s| s.parse::<usize>().ok())
                        .ok_or(Error::InvalidParameter("communications handle"))?;
                    if id == 0
                        || id == usize::MAX
                        || (cfg!(unix) && (id > i32::MAX as usize || (!socket && id >= 1024)))
                        || self.launcher.inherited.is_some_and(|(_, s)| s != socket)
                    {
                        return Err(Error::InvalidParameter("communications handle"));
                    }
                    self.launcher.inherited = Some((id, socket));
                    self
                }
                Some("--drop" | "-d") => {
                    self.launcher.local = false;
                    self.launcher.drop_file = Some(value()?.into());
                    self
                }
                Some("--node" | "-n") => {
                    self.launcher.node = Some(number(value()?, 0, u16::MAX)?);
                    self
                }
                Some("--time" | "-t") => {
                    self.launcher.max_time = Some(Duration::from_secs(
                        u64::from(number(value()?, 0, 1440)?) * 60,
                    ));
                    self
                }
                _ => return Err(Error::InvalidParameter("command-line option")),
            };
        }
        let v = &self.launcher;
        if v.inherited.is_some() && v.local {
            return Err(Error::InvalidParameter("conflicting connections"));
        }
        Ok(self)
    }

    /// Start the session. Fatal V6 startup failures can exit the process
    /// directly, bypassing Rust destructors.
    pub fn init(self) -> Result<Door> {
        Ok(Door {
            session: backend::Session::start(self)?,
        })
    }

    /// Run a door and return to the BBS on either success or error.
    /// Rust unwinding triggers best-effort cleanup. The native startup
    /// limitations described on [Self::init] apply here as well.
    pub fn run<T>(self, application: impl FnOnce(&mut Door) -> Result<T>) -> Result<T> {
        let mut door = self.init()?;
        let result = application(&mut door);
        combine(result, door.finish())
    }
}

pub(crate) fn combine<T>(result: Result<T>, cleanup: Result<()>) -> Result<T> {
    match (result, cleanup) {
        (result, Ok(())) => result,
        (Ok(_), Err(cleanup)) => Err(cleanup),
        (Err(application), Err(cleanup)) => Err(Error::Cleanup {
            application: Box::new(application),
            cleanup: Box::new(cleanup),
        }),
    }
}

fn number(value: OsString, min: u16, max: u16) -> Result<u16> {
    value
        .to_str()
        .filter(|s| s.bytes().all(|b| b.is_ascii_digit()))
        .and_then(|s| s.parse().ok())
        .filter(|n| (min..=max).contains(n))
        .ok_or(Error::InvalidParameter("numeric option"))
}

#[cfg(test)]
mod launch_tests {
    use super::*;
    #[test]
    fn resolution_precedes_claim() {
        let policy = LaunchOverrides {
            local: true,
            ..Default::default()
        };
        let config = DoorBuilder::default()
            .args(["--drop", "other.sys"])
            .unwrap()
            .overrides(policy)
            .resolve()
            .unwrap();
        assert!(config.local && config.launcher.drop_file.is_none());
    }
    #[cfg(unix)]
    #[test]
    fn reject_local_telnet_before_claim() {
        let f = std::env::temp_dir().join(format!("od-telnet-{}", std::process::id()));
        std::fs::create_dir(&f).unwrap();
        let f = f.join("DOOR32.SYS");
        std::fs::write(&f, b"2\n7\n57600\nBBS\n17\nAda\nAda\n42\n60\n1\n3\n").unwrap();
        let record = crate::DropRecord::read(&f, crate::DropFileFormat::Door32).unwrap();
        let direct = DoorBuilder::default()
            .drop_file(&f)
            .local_stdio(true)
            .resolve();
        std::fs::remove_file(&f).unwrap();
        std::fs::remove_dir(f.parent().unwrap()).unwrap();
        assert!(matches!(direct, Err(Error::InvalidParameter(_))));
        assert!(matches!(
            DoorBuilder::default()
                .drop_record(record)
                .local_stdio(true)
                .resolve(),
            Err(Error::InvalidParameter(_))
        ));
    }
}
