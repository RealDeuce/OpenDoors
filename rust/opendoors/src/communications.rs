use crate::{Door, DoorBuilder, Result};
use std::{fs::File, net::TcpStream};

/// Transport selected by the native session.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum CommMethod {
    /// Local operation with no remote driver.
    Local,
    /// Legacy FOSSIL communications driver.
    Fossil,
    /// Legacy direct UART driver.
    Internal,
    /// Windows serial device.
    Win32,
    /// Door32 communications driver.
    Door32,
    /// Connected network socket.
    Socket,
    /// Standard input and output or an inherited Unix stream.
    Stdio,
    /// Unrecognized native communications method number.
    Other(u8),
}

/// Hardware flow control for a numbered serial port.
#[derive(Debug, Default, Clone, Copy, PartialEq, Eq)]
pub enum FlowControl {
    /// Let the serial driver select its flow control.
    #[default]
    Default,
    /// Use hardware request-to-send and clear-to-send signals.
    RtsCts,
    /// Disable hardware flow control.
    None,
}

/// UART receive interrupt threshold, in bytes.
#[derive(Debug, Default, Clone, Copy, PartialEq, Eq)]
pub enum FifoTrigger {
    /// Let the UART driver select its interrupt threshold.
    #[default]
    Default,
    /// Trigger when one byte is available.
    One,
    /// Trigger at four buffered bytes.
    Four,
    /// Trigger at eight buffered bytes.
    Eight,
    /// Trigger at fourteen buffered bytes.
    Fourteen,
    /// Unrecognized setting reported by a launcher. Rejected on input.
    Other(u8),
}

/// Serial initialization inputs. Zero selects the native default for numeric
/// fields. A pre-opened transport bypasses numbered-port setup. Hardware
/// address, IRQ, UART FIFO and FOSSIL options apply to legacy drivers only.
#[derive(Debug, Default, Clone, Copy, PartialEq, Eq)]
pub struct SerialOptions {
    /// UART base I/O port address.
    pub address: u16,
    /// Zero or 1 through 14.
    pub irq: u8,
    /// Hardware handshake policy.
    pub flow: FlowControl,
    /// Requested input buffer size in bytes.
    pub receive_buffer: u16,
    /// Requested output buffer size in bytes.
    pub transmit_buffer: u16,
    /// Receive FIFO threshold on a compatible UART.
    pub fifo_trigger: FifoTrigger,
    /// Disable UART FIFO buffering.
    pub disable_fifo: bool,
    /// Bypass the legacy FOSSIL driver.
    pub disable_fossil: bool,
}

/// Snapshot of transport selection and native settings.
#[derive(Debug, Clone, PartialEq, Eq)]
#[non_exhaustive]
pub struct Communications {
    /// Driver currently selected by OpenDoors.
    pub method: CommMethod,
    /// Configured serial defaults, even when using another transport.
    pub serial: SerialOptions,
    /// Whether the launch requested socket handling.
    pub uses_socket: bool,
    /// Nonzero launcher or builder identifier for diagnostics only. It can
    /// outlive the connection. Zero, including a launch on stdin, yields None.
    pub handle: Option<usize>,
    /// Modem command configured for dropping DTR at hangup.
    pub disable_dtr_command: String,
}

#[derive(Debug)]
pub(crate) enum Endpoint {
    Socket(TcpStream),
    Device(File),
}

impl DoorBuilder {
    /// Configure flow, buffers and legacy serial options before initialization.
    pub fn serial(mut self, options: SerialOptions) -> Self {
        self.serial = options;
        self
    }

    /// Run directly on an owned, connected TCP stream. Skips drop files
    /// and starts with a 60 minute allowance. Native shutdown closes the
    /// socket. Clones share transport options and disconnects.
    pub fn socket(mut self, stream: TcpStream) -> Self {
        self.local = false;
        self.drop_file = None;
        self.endpoint = Some(Endpoint::Socket(stream));
        self
    }

    /// Run directly on an open Windows serial device or a duplex Unix
    /// descriptor. Skips drop files. Keeps the file alive until shutdown.
    pub fn serial_handle(mut self, device: impl Into<File>) -> Self {
        self.local = false;
        self.drop_file = None;
        self.endpoint = Some(Endpoint::Device(device.into()));
        self
    }

    /// Set the modem command for disabling DTR handling on exit.
    /// Empty selects the native startup default.
    pub fn disable_dtr_command(mut self, command: impl Into<String>) -> Self {
        self.dtr_command = command.into();
        self
    }
}

impl Door {
    /// Read transport settings without borrowing a native handle.
    pub fn communications(&mut self) -> Result<Communications> {
        self.session.communications()
    }

    /// Replace the exit modem command with up to 39 CP437 bytes.
    /// Use [Self::set_dtr] to change the line state directly.
    pub fn set_disable_dtr_command(&mut self, command: &str) -> Result<()> {
        self.session.set_disable_dtr_command(command)
    }
}
