#[cfg(test)]
#[path = "ski/tests.rs"]
mod tests;
// The game has one simulation step per 100 ms frame. Wall time is only
// used by the driver. The simulation and score format are deterministic.
mod common;
#[path = "common/storage.rs"]
mod storage;
use opendoors::{Color, Door, Error, Key, Result};
use std::{
    process::ExitCode,
    time::{Duration, Instant, SystemTime, UNIX_EPOCH},
};

const FRAME: Duration = Duration::from_millis(100);
const FILE: &str = "ski-rust.tsv";
type Scores = Vec<(u32, String)>;

struct Run {
    player: i32,
    left: i32,
    width: i32,
    direction: i32,
    score: u32,
    seed: u32,
}
impl Run {
    fn new(seed: u32) -> Self {
        Self {
            player: 20,
            left: 5,
            width: 30,
            direction: 1,
            score: 0,
            seed,
        }
    }
    fn steer(&mut self, key: Key) {
        match key {
            Key::Left | Key::Char('a' | 'A') => self.player -= 1,
            Key::Right | Key::Char('d' | 'D') => self.player += 1,
            _ => {}
        }
        self.player = self.player.clamp(0, 39);
    }
    fn advance(&mut self) -> bool {
        self.seed = self.seed.wrapping_mul(1664525).wrapping_add(1013904223);
        if self.seed < u32::MAX / 10 {
            self.direction *= -1;
        }
        if self.left + self.direction < 0 || self.left + self.width + self.direction >= 40 {
            self.direction *= -1;
        }
        self.left += self.direction;
        if self.player <= self.left || self.player >= self.left + self.width {
            return false;
        }
        self.score += 1;
        if self.score.is_multiple_of(100) && self.width > 4 {
            self.width -= 1;
        }
        true
    }
    fn draw(&self, d: &mut Door, ansi: bool) -> Result<()> {
        let line: String = (0..40)
            .map(|i| {
                if i == self.player {
                    'o'
                } else if i == self.left || i == self.left + self.width {
                    if self.direction == 1 {
                        '\\'
                    } else {
                        '/'
                    }
                } else {
                    ' '
                }
            })
            .collect();
        if ansi {
            d.set_color(Color::LightCyan, Color::Black)?;
        }
        d.println(format_args!(
            "{line} Score {}  Player {}",
            self.score, self.player
        ))
    }
}

fn record(scores: &mut Scores, points: u32, name: &str) {
    scores.push((points, name.chars().filter(|c| !c.is_control()).collect()));
    scores.sort_by_key(|s| std::cmp::Reverse(s.0));
    scores.truncate(15);
}

fn serialize(scores: &Scores) -> String {
    let mut text = String::from("SKI1\n");
    for (points, name) in scores {
        text.push_str(&format!("{points}\t{name}\n"));
    }
    text
}

fn parse(text: &str) -> Result<Scores> {
    let bad = || Error::InvalidParameter("Ski score record");
    let mut lines = text.lines();
    if lines.next() != Some("SKI1") || !text.ends_with('\n') {
        return Err(bad());
    }
    let mut scores = Vec::new();
    for line in lines {
        let (points, name) = line.split_once('\t').ok_or_else(bad)?;
        if scores.len() >= 15 || name.chars().any(char::is_control) {
            return Err(bad());
        }
        scores.push((points.parse().map_err(|_| bad())?, name.to_owned()));
    }
    Ok(scores)
}
fn load() -> Result<Scores> {
    let bytes = storage::load(FILE, 8192)?;
    if bytes.is_empty() {
        return Ok(Vec::new());
    }
    parse(std::str::from_utf8(&bytes).map_err(|_| Error::Encoding)?)
}

fn play(d: &mut Door) -> Result<()> {
    let ansi = d.terminal()?.ansi;
    let user = d.user()?;
    let timeout = Duration::from_secs(10);
    if ansi {
        d.clear_screen()?;
    }
    d.println("Ski   High scores")?;
    for (points, name) in d.with_reservation("SkiScores", timeout, load)? {
        d.println(format_args!("{points:>7}   {name}"))?;
    }
    d.println("Steer with arrows or A/D. Press Q to quit.")?;
    let seed = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .subsec_nanos();
    let mut run = Run::new(seed);
    'game: loop {
        let end = Instant::now() + FRAME;
        run.draw(d, ansi)?;
        while let Some(left) = end.checked_duration_since(Instant::now()) {
            let Some(event) = d.read_event_timeout(left)? else {
                break;
            };
            match event.key {
                Key::Char('q' | 'Q' | '\x1b') => break 'game,
                key => run.steer(key),
            }
        }
        if !run.advance() {
            d.println("Off the course!")?;
            break;
        }
    }
    if ansi {
        d.set_attribute(7)?;
    }
    d.with_reservation("SkiScores", timeout, || {
        let mut scores = load()?;
        record(&mut scores, run.score, &user.name);
        storage::replace(FILE, serialize(&scores).as_bytes())?;
        Ok(())
    })?;
    d.println(format_args!("Final score {}", run.score))
}
fn main() -> ExitCode {
    common::launch("Ski", |config| config.registry("ski-rust.syn").run(play))
}
