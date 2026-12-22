use opendoors::{Door, Error, Result};

/// Use only with trusted menu text. V6 still prints the text on a plain
/// terminal, but reports that it couldn't change the attribute.
pub fn colored(d: &mut Door, text: &str) -> Result<()> {
    match d.print_colored(text) {
        Err(Error::NoAnsi) => Ok(()),
        result => result,
    }
}
