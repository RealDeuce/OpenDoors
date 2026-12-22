//! Display two lines, wait for a key and return to the BBS, like ex_hello.c.
mod common;
use std::process::ExitCode;

fn main() -> ExitCode {
    common::launch("Hello", |builder| {
        builder.run(|door| {
            door.print("Hello world! This is a very simple OpenDoors program.\n\r")?;
            door.print("Press any key to return to the BBS!\n\r")?;
            door.read_key()?;
            Ok(())
        })
    })
}
