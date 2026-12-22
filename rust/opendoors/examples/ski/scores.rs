//! Update the shared ranking under one reservation. Release it before
//! displaying the board or waiting for a key.
use super::{colored, date, storage, Door, Duration, Error, Result};

const FILE: &str = "ski-rust.tsv";
const LIMIT: usize = 15;
const WAIT: Duration = Duration::from_secs(10);

#[derive(Debug, PartialEq)]
struct Score {
    points: u32,
    name: String,
    played: u32,
}

fn record(scores: &mut Vec<Score>, points: u32, name: &str, played: u32) -> bool {
    // The newest score wins a tie, including a tie for the last place.
    let index = scores.partition_point(|row| row.points > points);
    if index >= LIMIT {
        return false;
    }
    let name = name.chars().filter(|c| !c.is_control()).take(35).collect();
    scores.insert(
        index,
        Score {
            points,
            name,
            played,
        },
    );
    scores.truncate(LIMIT);
    true
}

fn serialize(scores: &[Score]) -> String {
    let mut text = String::from("SKI2\n");
    for Score {
        points,
        name,
        played,
    } in scores
    {
        text.push_str(&format!("{points}\t{name}\t{played}\n"));
    }
    text
}

fn parse(text: &str) -> Result<Vec<Score>> {
    let bad = || Error::InvalidParameter("Ski score record");
    let mut lines = text.lines();
    if lines.next() != Some("SKI2") || !text.ends_with('\n') {
        return Err(bad());
    }
    let mut scores = Vec::new();
    for line in lines {
        let (points, rest) = line.split_once('\t').ok_or_else(bad)?;
        let (name, played) = rest.split_once('\t').ok_or_else(bad)?;
        if scores.len() >= LIMIT || name.chars().any(char::is_control) {
            return Err(bad());
        }
        scores.push(Score {
            points: points.parse().map_err(|_| bad())?,
            name: name.to_owned(),
            played: played.parse().map_err(|_| bad())?,
        });
    }
    Ok(scores)
}

fn load() -> Result<Vec<Score>> {
    let bytes = storage::load(FILE, 8192)?;
    if bytes.is_empty() {
        return Ok(Vec::new());
    }
    parse(std::str::from_utf8(&bytes).map_err(|_| Error::Encoding)?)
}

pub fn save(d: &mut Door, points: u32) -> Result<bool> {
    let user = d.user()?;
    let played = date::now().ok_or(Error::InvalidParameter("play date"))?;
    d.with_reservation("SkiScores", WAIT, || {
        let mut scores = load()?;
        if !record(&mut scores, points, &user.name, played) {
            return Ok(false);
        }
        storage::replace(FILE, serialize(&scores).as_bytes())?;
        Ok(true)
    })
}

pub fn show(d: &mut Door) -> Result<()> {
    d.clear_screen()?;
    match d.with_reservation("SkiScores", WAIT, load) {
        Ok(scores) => {
            colored(d, "`bright green`Player                            Score     Record Date`dark green`\n\r")?;
            d.repeat('─', 79)?;
            d.print("\n\r")?;
            for Score {
                points,
                name,
                played,
            } in scores
            {
                if points == 0 {
                    break;
                }
                let t = date::local(played).ok_or(Error::InvalidParameter("play date"))?;
                let hour = (t.hour() + 11) % 12 + 1;
                let suffix = if t.hour() < 12 { "AM" } else { "PM" };
                d.print(format_args!(
                    "{name:<32.32}  {points:<8}  {} {:02}, {} at {hour:02}:{:02}{suffix}\n\r",
                    t.month(),
                    t.day(),
                    t.year(),
                    t.minute()
                ))?;
            }
        }
        Err(Error::Io(_) | Error::InvalidParameter(_) | Error::Encoding | Error::Timeout) => {
            colored(d, "`bright red`Unable to access high score file!\n\r")?
        }
        Err(error) => return Err(error),
    }
    d.repeat('─', 79)?;
    colored(
        d,
        "\n\r\n\r`bright white`Press [ENTER]/[RETURN] to continue: ",
    )?;
    d.answer_byte(b"\n\r")?;
    Ok(())
}

#[test]
fn same_player_and_score_keep_their_own_dates() -> Result<()> {
    let text = "SKI2\n42\tRenée\t200\n42\tRenée\t100\n";
    assert_eq!(serialize(&parse(text)?), text);
    for bad in [
        "SKI1\n42\tAda\n",
        "SKI2\n42\tAda\n",
        "SKI2\n42\tAda\t4294967296\n",
        "SKI2\n42\tAda\t10",
    ] {
        assert!(parse(bad).is_err());
    }
    Ok(())
}

#[test]
fn portable_scores() -> Result<()> {
    let mut scores = Vec::new();
    for points in 1..=20 {
        assert!(record(&mut scores, points, "Renée", 100));
    }
    assert_eq!(scores.len(), 15);
    assert_eq!(scores[0].points, 20);
    assert!(record(&mut scores, 20, "Tied", 200));
    assert_eq!(scores[0].name, "Tied");
    assert!(!record(&mut scores, 1, "Too low", 300));
    assert_eq!(parse(&serialize(&scores))?, scores);
    assert!(parse("3\tA\n").is_err());
    assert!(parse("SKI2\nwrong\tA\t100\n").is_err());
    Ok(())
}
