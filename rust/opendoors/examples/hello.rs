//! The smallest complete caller interaction.
mod common;
use std::process::ExitCode;

fn main() -> ExitCode {
    common::launch("Hello", |builder| {
        builder.run(|door| {
            let user = door.user()?;
            door.println(format_args!("Hello, {}!", user.name))?;
            door.println("Press any key to return to the BBS.")?;
            door.read_key()?;
            Ok(())
        })
    })
}
