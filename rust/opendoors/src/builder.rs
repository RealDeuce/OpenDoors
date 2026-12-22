use crate::{backend, Door, Encoding, EncodingErrors, Error, Inactivity, Result, TelnetBinary};
use std::{ffi::OsString, path::PathBuf, time::Duration};

/// The portable launch options accepted by [DoorBuilder::args].
pub const USAGE: &str =
    "[-l|--local] [-d|--drop PATH] [-n|--node NUMBER] [-t|--time MINUTES] [--silent] [--telnet-binary none|rx|tx|both] [-h|--help]";

/// Settings accumulated before the one native initialization attempt.
#[derive(Default, Debug)]
#[must_use]
pub struct DoorBuilder {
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

    /// Set a native file or directory path (up to 59 bytes in V6).
    /// The launcher's BBSDEV_DRP environment variable takes precedence.
    pub fn drop_file(mut self, path: impl Into<PathBuf>) -> Self {
        self.endpoint = None;
        self.local = false;
        self.drop_file = Some(path.into());
        self
    }

    /// Supply a default node. TASK, SBBSNNUM or the BBS record can override it.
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

    /// Parse portable arguments without invoking the exiting V6 parser.
    /// The last setting wins, including the choice of local mode or drop file.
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
                Some("--local" | "-l") => self.local(),
                Some("--telnet-binary") => {
                    let mode = value()?;
                    let mode = mode
                        .to_str()
                        .ok_or(Error::InvalidParameter("Telnet BINARY mode"))?;
                    self.telnet_binary_fallback(match mode.to_ascii_lowercase().as_str() {
                        "none" => TelnetBinary::None,
                        "rx" => TelnetBinary::Receive,
                        "tx" => TelnetBinary::Transmit,
                        "both" => TelnetBinary::Both,
                        _ => return Err(Error::InvalidParameter("Telnet BINARY mode")),
                    })
                }
                Some("--silent") => self.silent(),
                Some("--drop" | "-d") => self.drop_file(value()?),
                Some("--node" | "-n") => self.node(number(value()?, 1, u16::MAX)?),
                Some("--time" | "-t") => self.max_time(Duration::from_secs(
                    u64::from(number(value()?, 0, 1440)?) * 60,
                )),
                _ => return Err(Error::InvalidParameter("command-line option")),
            };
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
