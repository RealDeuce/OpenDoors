use crate::{backend, Door, DoorBuilder, Result};
use std::ffi::{OsStr, OsString};

/// A child program and its individual arguments. Use with [Door::run_program]
/// or [Door::launch_program].
#[derive(Clone)]
#[must_use]
pub struct Program {
    pub(crate) path: OsString,
    pub(crate) name: Option<OsString>,
    pub(crate) arguments: Vec<OsString>,
    pub(crate) environment: Option<Vec<(OsString, OsString)>>,
}

impl Program {
    /// Use a path or an executable name for native lookup. Prefer an
    /// absolute path to avoid searching the door's working directory.
    pub fn new(path: impl Into<OsString>) -> Self {
        Self {
            path: path.into(),
            name: None,
            arguments: Vec::new(),
            environment: None,
        }
    }

    /// Override the program name supplied as argument zero.
    pub fn arg0(mut self, value: impl Into<OsString>) -> Self {
        self.name = Some(value.into());
        self
    }

    /// Append a literal argument. Do not add quotes for spaces.
    pub fn arg(mut self, value: impl Into<OsString>) -> Self {
        self.arguments.push(value.into());
        self
    }

    /// Append a sequence of literal arguments.
    pub fn args(mut self, values: impl IntoIterator<Item = impl Into<OsString>>) -> Self {
        self.arguments.extend(values.into_iter().map(Into::into));
        self
    }

    /// Supply the complete child environment. Without this call the
    /// program inherits the parent environment. An empty iterator clears it.
    pub fn environment<K: Into<OsString>, V: Into<OsString>>(
        mut self,
        pairs: impl IntoIterator<Item = (K, V)>,
    ) -> Self {
        self.environment = Some(
            pairs
                .into_iter()
                .map(|(k, v)| (k.into(), v.into()))
                .collect(),
        );
        self
    }
}

impl DoorBuilder {
    /// Split native command bytes before initialization. Includes the
    /// program-name position, empty on Unix. Quotes group arguments only
    /// on Windows. Use [Door::split_command_line] in an active session.
    pub fn split_command_line(command: impl AsRef<[u8]>) -> Result<Vec<Vec<u8>>> {
        backend::split_before_init(command.as_ref())
    }
}

impl Door {
    /// Tokenize a native command tail. The result includes argument zero
    /// and at most 4095 further arguments. No shell expansion is performed.
    pub fn split_command_line(&mut self, command: impl AsRef<[u8]>) -> Result<Vec<Vec<u8>>> {
        self.session.split_command_line(command.as_ref())
    }

    /// Wait for a child and return its exit status as reported by V6.
    /// A nonzero exit can be successful. Windows narrows the status to
    /// 16 bits. V6 cannot distinguish a narrowed -1 from launch failure.
    pub fn run_program(&mut self, program: &Program) -> Result<i16> {
        self.session.program(program, true)
    }

    /// Start a child without waiting. No process handle or portable
    /// identifier is returned. The child may outlive the door.
    pub fn launch_program(&mut self, program: &Program) -> Result<()> {
        self.session.program(program, false).map(|_| ())
    }

    /// Execute trusted, preformatted command text and wait for completion.
    /// Unix uses the system shell. Windows splits at the first space and
    /// passes the rest as a command tail. Prefer [Self::run_program] for
    /// literal arguments and exit status.
    pub fn run_command(&mut self, command: impl AsRef<OsStr>) -> Result<()> {
        self.session.command_line(command.as_ref())
    }

    /// Read whether V6 freezes the caller's remaining time for a waited child.
    pub fn spawn_freeze_time(&mut self) -> Result<bool> {
        self.session.spawn_freeze_time()
    }

    /// Set time accounting for waited children. The Unix shell path through
    /// [Self::run_command] bypasses this policy.
    pub fn set_spawn_freeze_time(&mut self, freeze: bool) -> Result<()> {
        self.session.set_spawn_freeze_time(freeze)
    }
}
