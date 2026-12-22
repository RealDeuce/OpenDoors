//! Draw an indexed pattern on the operator display for up to five seconds.
mod common;
use opendoors::{BitmapEvent, BitmapMode, Error, InputWait};
use std::{process::ExitCode, time::Duration};

fn main() -> ExitCode {
    common::launch("Bitmap", |builder| {
        builder.run(|door| {
            let mode = BitmapMode::new(160, 100, 4).aspect(4, 3);
            let message = match door.open_bitmap(mode) {
                Err(Error::Unsupported(_)) => "Operator graphics unavailable.",
                Err(error) => return Err(error),
                Ok(mut window) => {
                    let colors = [
                        [16, 31, 58],
                        [22, 111, 138],
                        [239, 177, 74],
                        [251, 237, 198],
                    ];
                    let pixels: Vec<_> = (0..100)
                        .flat_map(|y| (0..160).map(move |x| ((x / 10 + y / 10) % 4) as u8))
                        .collect();
                    window.present(&pixels, 160, &colors)?;
                    let end = window.door().elapsed()? + Duration::from_secs(5);
                    while let Some(BitmapEvent::Mouse { .. }) =
                        window.wait(InputWait::Until(end))?
                    {}
                    "Text display restored."
                }
            };
            door.println(message)
        })
    })
}
