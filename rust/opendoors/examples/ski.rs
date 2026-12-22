//! Grand Slalom, following ex_ski.c. The simulation takes one step per
//! frame. Its only source of randomness is the seed supplied by the driver.
mod common;
#[path = "common/date.rs"]
mod date;
#[path = "common/display.rs"]
mod display;
#[path = "ski/scores.rs"]
mod scores;
#[path = "common/storage.rs"]
mod storage;
#[cfg(test)]
#[path = "ski/tests.rs"]
mod tests;

use display::colored;
use opendoors::{Color, Destination, Door, Error, Key, Result, Shutdown, Terminal};
use std::{process::ExitCode, time::Duration};

const FRAME: Duration = Duration::from_millis(100);
const SHRINK_AFTER: u32 = 100;

enum Side {
    Left,
    Right,
}

struct Run {
    player: i32,
    left: i32,
    right: i32,
    direction: i32,
    score: u32,
    seed: u32,
}

impl Run {
    fn new(seed: u32) -> Self {
        Self {
            player: 17,
            left: 1,
            right: 32,
            direction: 1,
            score: 0,
            seed,
        }
    }

    fn steer(&mut self, key: Key) {
        match key {
            Key::Char('q' | 'Q') => self.player -= 1,
            Key::Char('w' | 'W') => self.player += 1,
            _ => {}
        }
    }

    fn random_percent(&mut self) -> u32 {
        self.seed = self.seed.wrapping_mul(1664525).wrapping_add(1013904223);
        self.seed / (u32::MAX / 100 + 1)
    }

    fn move_course(&mut self, turn: bool, shrink: Option<Side>) {
        if turn {
            self.direction *= -1;
        } else {
            self.left += self.direction;
            self.right += self.direction;
        }
        match shrink {
            Some(Side::Left) => self.left += 1,
            Some(Side::Right) => self.right -= 1,
            None => {}
        }
        if self.left < 1 {
            self.direction = 1;
            self.left += 1;
            self.right += 1;
        } else if self.right > 79 {
            self.direction = -1;
            self.left -= 1;
            self.right -= 1;
        }
    }

    fn advance(&mut self) -> bool {
        if self.player <= self.left || self.player >= self.right {
            return false;
        }
        self.score += 1;
        true
    }

    fn draw(&self, d: &mut Door, terminal: Terminal) -> Result<()> {
        let spaces = self.left - 1;
        if terminal.ansi && spaces > 0 {
            d.write_emulated(format!("\x1b[{spaces:02}C").as_bytes(), Destination::Both)?;
        } else if spaces > 0 {
            d.repeat(' ', spaces as u8)?;
        }
        let (edge, snow, skier) = if terminal.ansi || terminal.avatar {
            d.set_color(Color::White, Color::Red)?;
            ('▀', '█', '■')
        } else {
            (if self.direction == 1 { '\\' } else { '/' }, ' ', 'o')
        };
        d.print(edge)?;
        d.repeat(snow, (self.player - self.left - 1) as u8)?;
        d.print(skier)?;
        d.repeat(snow, (self.right - self.player - 1) as u8)?;
        d.print(edge)
    }
}

fn play(d: &mut Door) -> Result<()> {
    let terminal = d.terminal()?;
    if terminal.ansi || terminal.avatar {
        d.set_color(Color::White, Color::DarkGrey)?;
    }
    d.clear_screen()?;
    if terminal.ansi || terminal.avatar {
        d.set_attribute(15)?;
    }
    let mut run = Run::new(date::now().unwrap_or_default());
    loop {
        // Include drawing time and every keystroke in one fixed deadline.
        let end = d.elapsed()? + FRAME;
        run.draw(d, terminal)?;
        let backup = run.right - run.player + 1;
        let turn = run.random_percent() < 10;
        let shrink = (run.score + 1).is_multiple_of(SHRINK_AFTER);
        let side = shrink.then(|| {
            if run.random_percent() < 50 {
                Side::Left
            } else {
                Side::Right
            }
        });
        run.move_course(turn, side);
        if shrink {
            d.print("\x07")?;
        }
        while let Some(event) = d.read_event_until(end)? {
            run.steer(event.key);
        }
        if !run.advance() {
            break;
        }
        if terminal.ansi {
            // Replace the skier on the previous line with a track.
            d.write_emulated(format!("\x1b[{backup:02}D").as_bytes(), Destination::Both)?;
            d.set_color(Color::White, Color::Grey)?;
            d.print('▓')?;
            d.set_color(Color::White, Color::DarkGrey)?;
        }
        d.print("\r\n")?;
    }

    if terminal.ansi || terminal.avatar {
        d.set_color(Color::Grey, Color::Black)?;
    }
    d.clear_screen()?;
    colored(d, "`bright red`       !!! Game Over !!!\n\r\n\r")?;
    colored(d, "`dark green`You have veered off the course!\n\r\n\r")?;
    d.print(format_args!("Your Score is: {}\n\r", run.score))?;
    match scores::save(d, run.score) {
        Ok(true) => d.print("Congratulations! You have made it to the high score list!\n\r")?,
        Ok(false) => {}
        Err(Error::Io(_) | Error::InvalidParameter(_) | Error::Encoding | Error::Timeout) => {
            colored(d, "`bright red`Unable to access high score file!\n\r")?
        }
        Err(error) => return Err(error),
    }
    colored(
        d,
        "`bright white`\n\rPress [ENTER]/[RETURN] to return to menu: ",
    )?;
    d.answer_byte(b"\n\r")?;
    Ok(())
}

fn menu(d: &mut Door) -> Result<()> {
    loop {
        d.clear_screen()?;
        colored(
            d,
            "`bright white`                █▀▀ █▀▄ █▀▄ █▄ █ █▀▄   █▀▀ █   █▀█ █   █▀█ █▀█▀█\n\r",
        )?;
        colored(d, concat!(
            "`bright red`────────────────`bright white`█▀█`bright red`─`bright white`█▀▄",
            "`bright red`─`bright white`█▀█`bright red`─`bright white`█`bright red`─`bright white`▀█",
            "`bright red`─`bright white`█`bright red`─`bright white`█`bright red`───`bright white`▀▀█",
            "`bright red`─`bright white`█`bright red`───`bright white`█▀█`bright red`─`bright white`█",
            "`bright red`───`bright white`█`bright red`─`bright white`█`bright red`─`bright white`█",
            "`bright red`─`bright white`█`bright red`─`bright white`█`bright red`───────────────",
        ))?;
        colored(d, "\n\r`bright white`                ▀▀▀ ▀ ▀ ▀ ▀ ▀  ▀ ▀▀    ▀▀▀ ▀▀▀ ▀ ▀ ▀▀▀ ▀▀▀ ▀ ▀ ▀\n\r\n\r")?;
        colored(d, concat!(
            "`dark green`Prepare yourself for the challenge of Grand Slalom downhill skiing!\n\r\n\r",
            "When `flashing dark green`playing`dark green` the game, press:\n\r",
            "`dark green`          [`bright green`Q`dark green`] key to ski left\n\r",
            "          [`bright green`W`dark green`] key to ski right\n\r\n\r",
            "All that you have to do is ski within the slalom course.\n\r",
            "It may sound easy - but be warned - it gets harder as you go!\n\r",
            "(Each time you hear the beep, the course becomes a bit narrower.)\n\r\n\r",
            "`bright white`Now, press [ENTER] to begin game, [H] to view High Scores, [E] to Exit: "
        ))?;
        match d.answer_byte(b"HE\n\r")? {
            b'H' => scores::show(d)?,
            b'E' => return d.print("\n\rGoodbye from SKIGAME!\n\r"),
            _ => play(d)?,
        }
    }
}

fn main() -> ExitCode {
    common::launch("Grand Slalom", |builder| {
        let mut door = builder
            .program("Grand Slalom", "Version 6.00")
            .copyright("Copyright 1991-1996 by Brian Pirie")
            .registry("ski-rust.syn")
            .init()?;
        menu(&mut door)?;
        door.exit_process(Shutdown {
            code: 10,
            hangup: false,
        })
    })
}
