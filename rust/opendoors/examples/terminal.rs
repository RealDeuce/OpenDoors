//! Report effective terminal settings and wait for one key by a fixed deadline.
mod common;
use std::{process::ExitCode, time::Duration};

fn main() -> ExitCode {
    common::launch("Terminal", |builder| {
        builder.run(|door| {
            let terminal = door.terminal()?;
            if terminal.ansi || terminal.avatar {
                door.print_colored("`bright cyan`Terminal`grey`\r\n")?;
            }
            door.println(format_args!(
                "{}x{} {:?}, 8-bit: {}",
                terminal.columns, terminal.rows, terminal.encoding, terminal.eight_bit
            ))?;
            door.println(format_args!(
                "ANSI: {}, AVATAR: {}, RIP: {}",
                terminal.ansi, terminal.avatar, terminal.rip
            ))?;
            door.println("Press a key within ten seconds.")?;
            let end = door.elapsed()? + Duration::from_secs(10);
            match door.read_event_until(end)? {
                Some(event) => door.println(format_args!("{:?}: {:?}", event.source, event.key)),
                None => door.println("Time is up."),
            }
        })
    })
}
