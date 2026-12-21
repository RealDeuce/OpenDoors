//! One remote binary echo exchange. After the ASCII greeting the peer
//! sends a two-byte big-endian length and up to 4096 bytes. Echo both.
//! Use a dedicated protocol client, never an interactive terminal.
mod common;

use opendoors::{Destination, Door, Error, Result, TelnetBinary};
use std::process::ExitCode;
use std::time::{Duration, Instant};

const LIMIT: Duration = Duration::from_secs(10);

fn require_binary(door: &mut Door) -> Result<()> {
    if door
        .telnet_binary()?
        .is_some_and(|s| s.mode != TelnetBinary::Both)
    {
        return Err(Error::Unsupported("requires bidirectional Telnet BINARY"));
    }
    Ok(())
}

fn exchange(door: &mut Door) -> Result<()> {
    require_binary(door)?;
    let deadline = Instant::now() + LIMIT;
    let remaining = || {
        deadline
            .checked_duration_since(Instant::now())
            .ok_or(Error::Timeout)
    };
    door.write_raw(b"ODBIN1", Destination::Remote, Some(remaining()?))
        .map_err(|failure| failure.error)?;

    let mut frame = [0; 4098];
    let mut received = 0;
    let mut end = 2;
    while received < end {
        received += door.read_raw(&mut frame[received..end], Some(remaining()?))?;
        // Processing input can replace the fallback with a STATUS report.
        require_binary(door)?;
        if received == 2 {
            end = 2 + usize::from(u16::from_be_bytes([frame[0], frame[1]]));
            if end > frame.len() {
                return Err(Error::InvalidParameter("frame length"));
            }
        }
    }
    door.reset_inactivity()?;
    let mut pending = &frame[..end];
    loop {
        require_binary(door)?;
        let slice = remaining()?.min(Duration::from_millis(250));
        match door.write_raw(pending, Destination::Remote, Some(slice)) {
            Ok(()) => return Ok(()),
            Err(failure) if matches!(failure.error, Error::Timeout) => pending = failure.unsent,
            Err(failure) => return Err(failure.error),
        }
    }
}

fn main() -> ExitCode {
    common::launch("Binary", |builder| {
        builder.run(|door| door.with_unsolicited_output_disabled(exchange))
    })
}
