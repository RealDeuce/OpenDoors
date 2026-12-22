use crate::DoorBuilder;
use std::{
    ffi::{OsStr, OsString},
    fmt,
    rc::Rc,
};

pub(crate) enum Input {
    Console(Vec<OsString>),
    Bytes(Vec<Vec<u8>>),
    Windows(Vec<u8>),
}
type Flag = Rc<dyn Fn(&str) -> bool>;
#[derive(Clone, Default)]
pub(crate) struct Handlers {
    pub flag: Option<Flag>,
    pub option: Option<crate::configuration::Handler>,
    pub help: Option<Rc<dyn Fn()>>,
}

#[derive(Default)]
pub(crate) struct CommandLine {
    pub input: Option<Input>,
    pub handlers: Handlers,
    pub help: Option<String>,
}

impl fmt::Debug for CommandLine {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("CommandLine")
            .field("enabled", &self.input.is_some())
            .finish_non_exhaustive()
    }
}

impl DoorBuilder {
    /// Parse the full V6 option set before initialization. Omit `argv[0]`.
    /// Accepts native Unix arguments and ASCII Windows console arguments.
    /// Use [Self::native_byte_args] for pre-encoded arguments.
    ///
    /// V6 exits on help, missing required values and Windows subsystem
    /// mismatches. Use [Self::args] for portable, non-exiting parsing.
    /// Supply the matching owned endpoint for -HANDLE or -SOCKET.
    pub fn native_args(mut self, args: impl IntoIterator<Item = impl AsRef<OsStr>>) -> Self {
        self.command_line.input = Some(Input::Console(
            args.into_iter()
                .map(|arg| arg.as_ref().to_owned())
                .collect(),
        ));
        self
    }
    /// Like [Self::native_args] with narrow argument bytes, excluding `argv[0]`.
    pub fn native_byte_args(mut self, args: impl IntoIterator<Item = impl AsRef<[u8]>>) -> Self {
        self.command_line.input = Some(Input::Bytes(
            args.into_iter()
                .map(|arg| arg.as_ref().to_owned())
                .collect(),
        ));
        self
    }
    /// Parse the original narrow WinMain command tail in a Windows GUI
    /// executable. V6 exits if called by a Windows console executable.
    pub fn win_main_args(mut self, tail: impl AsRef<[u8]>) -> Self {
        self.command_line.input = Some(Input::Windows(tail.as_ref().to_vec()));
        self
    }
    /// Return true to consume an unknown native option as a standalone flag.
    /// The CP437 keyword includes the original option prefix.
    pub fn on_native_flag(mut self, handler: impl Fn(&str) -> bool + 'static) -> Self {
        self.command_line.handlers.flag = Some(Rc::new(handler));
        self
    }
    /// Handle unknown options and their joined values as CP437 text.
    pub fn on_native_option(mut self, handler: impl Fn(&str, &str) + 'static) -> Self {
        self.command_line.handlers.option = Some(Rc::new(handler));
        self
    }
    /// Replace V6 help text. Native help terminates the process.
    pub fn native_help(mut self, text: impl Into<String>) -> Self {
        self.command_line.help = Some(text.into());
        self
    }
    /// Replace native help handling. The process exits with status zero
    /// when this callback returns, including after a contained panic.
    pub fn on_native_help(mut self, handler: impl Fn() + 'static) -> Self {
        self.command_line.handlers.help = Some(Rc::new(handler));
        self
    }
}
