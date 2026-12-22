//! Run with -LOCAL or a launcher. Try "Greeting Good morning" in door.cfg.
use opendoors::{ConfigFile, Door, Result};
use std::{cell::RefCell, rc::Rc};

fn main() -> Result<()> {
    let greeting = Rc::new(RefCell::new(String::from("Welcome")));
    let configured = greeting.clone();
    Door::builder()
        .program("Configured", "1")
        .config_file(ConfigFile::Default)
        .native_args(std::env::args_os().skip(1))
        .on_config_line(move |keyword, value| {
            if keyword == "GREETING" {
                configured.replace(value.to_owned());
            }
        })
        .run(|door| {
            let user = door.user()?;
            door.println(format_args!("{}, {}!", greeting.borrow(), user.name))
        })
}
