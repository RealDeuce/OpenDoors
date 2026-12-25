use crate::{Door, DoorBuilder, Result};
use std::{path::PathBuf, time::Duration};

/// Program identification used by native displays and logs.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct ProgramInfo {
    /// Program name shown to callers and operators.
    pub name: String,
    /// Version string paired with the program name.
    pub version: String,
    /// Copyright notice for the program's About display.
    pub copyright: String,
}

/// Compatibility storage. V6 ignores registration, copyright suppression
/// and key latency. Swap settings affect only DOS process launches.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct LegacySettings {
    /// Legacy registration holder name.
    pub registration_name: String,
    /// Numeric legacy registration key.
    pub registration_key: u32,
    /// Stored request to suppress the copyright notice.
    pub no_copyright: bool,
    /// Whole milliseconds up to u32::MAX.
    pub max_key_latency: Duration,
    /// Legacy request to keep the door resident during a child process.
    pub swapping_disabled: bool,
    /// Exclude expanded memory from legacy swapping.
    pub no_ems: bool,
    /// Directory for a legacy swap file, if configured.
    pub swap_path: Option<PathBuf>,
}

/// Startup state of the Windows GUI frame.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub enum WindowShow {
    /// Use the library's default window state.
    #[default]
    Default,
    /// Start with the frame minimized.
    Minimized,
    /// Preserve the startup value supplied to WinMain.
    Command(i32),
}

/// Shared Windows icon loaded from the system or the application's resources.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum WindowIcon {
    /// Standard Windows application icon.
    Application,
    /// System information icon.
    Information,
    /// System warning icon.
    Warning,
    /// System error icon.
    Error,
    /// System question mark icon.
    Question,
    /// Windows security shield icon.
    Shield,
    /// Numeric icon resource ID in the application executable.
    Resource(u16),
    /// Named icon resource in the application executable.
    NamedResource(String),
}

/// Windows frame options. Console applications store these without creating a frame.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct WindowOptions {
    /// Initial frame visibility and size state.
    pub show: WindowShow,
    /// Shared system or application icon. None leaves the default in place.
    pub icon: Option<WindowIcon>,
}

impl DoorBuilder {
    /// Supply up to 39 CP437 bytes of copyright text for the About dialog.
    pub fn copyright(mut self, notice: impl Into<String>) -> Self {
        self.copyright = notice.into();
        self
    }

    /// Supply compatibility fields before configuration processing.
    pub fn legacy(mut self, settings: LegacySettings) -> Self {
        self.legacy = settings;
        self
    }

    /// Set the Windows frame show command and shared icon. Unsupported on Unix.
    pub fn window(mut self, options: WindowOptions) -> Self {
        self.window = Some(options);
        self
    }
}

impl Door {
    /// Read the current program identification.
    pub fn program_info(&mut self) -> Result<ProgramInfo> {
        self.session.program_info()
    }

    /// Read compatibility storage after native initialization.
    pub fn legacy(&mut self) -> Result<LegacySettings> {
        self.session.legacy()
    }

    /// Validate and replace compatibility storage as a group.
    pub fn set_legacy(&mut self, settings: &LegacySettings) -> Result<()> {
        self.session.set_legacy(settings)
    }

    /// Inspect startup settings for the Windows frame. Unsupported on Unix.
    pub fn window_options(&mut self) -> Result<WindowOptions> {
        self.session.window_options()
    }
}

/// Effective launch settings after argument, configuration and drop-file processing.
#[derive(Debug, Clone, PartialEq, Eq)]
#[non_exhaustive]
pub struct LaunchSettings {
    /// Search path supplied to V6. A discovered file need not appear here.
    pub drop_file: Option<PathBuf>,
    /// Configured log name even when logging is disabled.
    pub log_file: PathBuf,
    /// A zero cap is reported as None.
    pub max_time: Option<Duration>,
    /// Whether startup explicitly requested local operation.
    pub force_local: bool,
    /// Current silent mode, including changes made during the session.
    pub silent: bool,
}

impl Door {
    /// Read effective startup options, including configuration overrides.
    pub fn launch_settings(&mut self) -> Result<LaunchSettings> {
        self.session.launch_settings()
    }

    /// Read and clear the transient native diagnostic.
    pub fn take_diagnostic(&mut self) -> Result<Option<i16>> {
        self.session.take_diagnostic()
    }

    /// Change display output and remote text decoding at an encoding boundary.
    /// Pending partial input must first be consumed or explicitly discarded.
    pub fn set_encoding(&mut self, encoding: crate::Encoding) -> Result<()> {
        self.session.set_encoding(encoding)
    }
}
