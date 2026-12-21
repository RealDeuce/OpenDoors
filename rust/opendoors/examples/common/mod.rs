use opendoors::{Door, DoorBuilder, EncodingErrors, Error, Result, USAGE};
use std::process::ExitCode;

pub fn launch(name: &str, run: impl FnOnce(DoorBuilder) -> Result<()>) -> ExitCode {
    let builder = Door::builder()
        .program(name, env!("CARGO_PKG_VERSION"))
        .encoding_errors(EncodingErrors::Replace);
    match builder.parse_args().and_then(run) {
        Ok(()) => ExitCode::SUCCESS,
        Err(Error::HelpRequested) => {
            println!("{name} {USAGE}");
            ExitCode::SUCCESS
        }
        Err(e) => {
            eprintln!("{name} failed: {e}");
            ExitCode::FAILURE
        }
    }
}
