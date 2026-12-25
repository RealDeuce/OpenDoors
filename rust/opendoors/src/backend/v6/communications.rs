use super::{sys, text, Session};
use crate::{
    communications::Endpoint, CommMethod, Communications, DoorBuilder, Error, FifoTrigger,
    FlowControl, Result, SerialOptions,
};
#[cfg(unix)]
use std::os::fd::{AsRawFd, IntoRawFd};
#[cfg(windows)]
use std::os::windows::io::{AsRawHandle, AsRawSocket, IntoRawSocket};
use std::{ffi::c_char, fs::File};

impl Endpoint {
    fn identifier(&self) -> usize {
        match self {
            #[cfg(unix)]
            Self::Socket(stream) => stream.as_raw_fd() as usize,
            #[cfg(unix)]
            Self::Device(file) => file.as_raw_fd() as usize,
            #[cfg(windows)]
            Self::Socket(stream) => stream.as_raw_socket() as usize,
            #[cfg(windows)]
            Self::Device(file) => file.as_raw_handle() as usize,
        }
    }

    // V6 borrows serial devices, but takes ownership of sockets once opened.
    pub(super) fn after_init(self, adopted: bool) -> Option<File> {
        match self {
            Self::Device(file) => Some(file),
            Self::Socket(stream) => {
                if adopted {
                    #[cfg(unix)]
                    let _ = stream.into_raw_fd();
                    #[cfg(windows)]
                    let _ = stream.into_raw_socket();
                }
                None
            }
        }
    }
}

pub(super) fn prepare(config: &DoorBuilder) -> Result<[c_char; 40]> {
    if config.launcher.inherited.is_some() && (config.endpoint.is_some() || config.local) {
        return Err(Error::InvalidParameter("conflicting connections"));
    }
    if config.serial.irq > 14 || matches!(config.serial.fifo_trigger, FifoTrigger::Other(_)) {
        return Err(Error::InvalidParameter("serial settings"));
    }
    if let Some(endpoint) = &config.endpoint {
        if let Endpoint::Socket(stream) = endpoint {
            stream.peer_addr()?;
        }
        let id = endpoint.identifier();
        // Zero means no handle. Only Unix stream I/O uses select.
        if id == 0 || (cfg!(unix) && matches!(endpoint, Endpoint::Device(_)) && id >= 1024) {
            return Err(Error::InvalidParameter("communications handle"));
        }
    }
    text::fixed(
        &text::encode(&config.dtr_command, config.encoding_errors)?,
        "DTR command",
    )
}

pub(super) unsafe fn startup(
    ptr: *mut sys::tODControl,
    config: &DoorBuilder,
    command: [c_char; 40],
) {
    // SAFETY: The caller holds the initialization claim and the endpoint
    // remains owned across the native initialization call.
    unsafe {
        let settings = config.serial;
        (*ptr).od_com_address = settings.address as i16;
        (*ptr).od_com_irq = settings.irq;
        (*ptr).od_com_rx_buf = settings.receive_buffer;
        (*ptr).od_com_tx_buf = settings.transmit_buffer;
        (*ptr).od_com_no_fifo = settings.disable_fifo.into();
        (*ptr).od_no_fossil = settings.disable_fossil.into();
        (*ptr).od_com_flow_control = match settings.flow {
            FlowControl::Default => sys::COM_DEFAULT_FLOW,
            FlowControl::RtsCts => sys::COM_RTSCTS_FLOW,
            FlowControl::None => sys::COM_NO_FLOW,
        } as u8;
        (*ptr).od_com_fifo_trigger = match settings.fifo_trigger {
            FifoTrigger::Default => 0,
            FifoTrigger::One => 1,
            FifoTrigger::Four => 4,
            FifoTrigger::Eight => 8,
            FifoTrigger::Fourteen => 14,
            FifoTrigger::Other(n) => n,
        };
        (*ptr).od_disable_dtr = command;
        if let Some((id, socket)) = config.launcher.inherited {
            // The launcher provides the identifier, just as in a drop file.
            // Never construct a second Rust owner for the native socket.
            (*ptr).od_open_handle = id;
            (*ptr).od_use_socket = socket.into();
            (*ptr).user_ansi = 1;
            (*ptr).user_timelimit = 60;
        } else if let Some(endpoint) = &config.endpoint {
            (*ptr).od_open_handle = endpoint.identifier();
            (*ptr).od_use_socket = matches!(endpoint, Endpoint::Socket(_)).into();
            (*ptr).baud = config.baud.max(1);
            (*ptr).od_force_local = 0;
            (*ptr).user_ansi = 1;
            (*ptr).user_timelimit = 60;
            if !config.override_endpoint {
                (*ptr).od_disable |= (sys::DIS_INFOFILE | sys::DIS_NAME_PROMPT) as sys::WORD;
            }
        }
    }
}

impl Session {
    pub(crate) fn communications(&mut self) -> Result<Communications> {
        let errors = self.errors;
        // SAFETY: Copy packed fields during an exclusive session call.
        self.call(|ptr| unsafe {
            let method = match u32::from((*ptr).od_com_method) {
                0 => CommMethod::Local,
                sys::COM_FOSSIL => CommMethod::Fossil,
                sys::COM_INTERNAL => CommMethod::Internal,
                sys::COM_WIN32 => CommMethod::Win32,
                sys::COM_DOOR32 => CommMethod::Door32,
                sys::COM_SOCKET => CommMethod::Socket,
                sys::COM_STDIO => CommMethod::Stdio,
                n => CommMethod::Other(n as u8),
            };
            Ok(Communications {
                method,
                uses_socket: (*ptr).od_use_socket != 0,
                handle: std::num::NonZeroUsize::new((*ptr).od_open_handle).map(|id| id.get()),
                disable_dtr_command: text::field(&(*ptr).od_disable_dtr, false, errors)?,
                serial: SerialOptions {
                    address: (*ptr).od_com_address as u16,
                    irq: (*ptr).od_com_irq,
                    flow: match u32::from((*ptr).od_com_flow_control) {
                        sys::COM_RTSCTS_FLOW => FlowControl::RtsCts,
                        sys::COM_NO_FLOW => FlowControl::None,
                        _ => FlowControl::Default,
                    },
                    receive_buffer: (*ptr).od_com_rx_buf,
                    transmit_buffer: (*ptr).od_com_tx_buf,
                    fifo_trigger: match (*ptr).od_com_fifo_trigger {
                        0 => FifoTrigger::Default,
                        1 => FifoTrigger::One,
                        4 => FifoTrigger::Four,
                        8 => FifoTrigger::Eight,
                        14 => FifoTrigger::Fourteen,
                        n => FifoTrigger::Other(n),
                    },
                    disable_fifo: (*ptr).od_com_no_fifo != 0,
                    disable_fossil: (*ptr).od_no_fossil != 0,
                },
            })
        })?
    }
    pub(crate) fn set_disable_dtr_command(&mut self, command: &str) -> Result<()> {
        let encoded = text::fixed(&text::encode(command, self.errors)?, "DTR command")?;
        // SAFETY: The fixed buffer is terminated and copied in full.
        self.call(|ptr| unsafe { (*ptr).od_disable_dtr = encoded })
    }
}
