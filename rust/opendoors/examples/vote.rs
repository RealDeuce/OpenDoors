//! Vote follows ex_vote.c. The record codec and multi-node updates live
//! separately so that the menu never waits for input while holding a ticket.
mod common;
#[path = "common/date.rs"]
mod date;
#[path = "common/display.rs"]
mod display;
#[path = "vote/records.rs"]
mod records;
#[path = "common/storage.rs"]
mod storage;
#[path = "vote/store.rs"]
mod store;
#[cfg(test)]
#[path = "vote/tests.rs"]
mod tests;

use display::colored;
use opendoors::{ConfigFile, Door, Encoding, Error, Result, TimeRemaining};
use records::*;
use std::{cell::Cell, process::ExitCode, rc::Rc};
use store::access;

fn wait(d: &mut Door) -> Result<()> {
    colored(d, "`bright white`Press [ENTER] to continue.\n\r")?;
    d.answer_byte(b"\n\r")?;
    Ok(())
}

fn rule(d: &mut Door) -> Result<()> {
    let term = d.terminal()?;
    d.repeat(if term.ansi || term.avatar { '─' } else { '-' }, 79)?;
    d.print("\n\r")
}

fn heading(d: &mut Door, title: &str) -> Result<()> {
    d.clear_screen()?;
    colored(d, "`bright red`")?;
    d.print(format_args!("{title}\n\r"))?;
    colored(d, "`dark red`")?;
    rule(d)
}

fn add(d: &mut Door, name: &str, encoding: Encoding) -> Result<()> {
    heading(d, "                                Add A Question")?;
    colored(
        d,
        "\n\r`bright green`Enter Your Question (blank line cancels)\n\r",
    )?;
    colored(
        d,
        "`dark green`[----------------------------------------------------------------------]\n\r ",
    )?;
    let title = d.read_line(70)?;
    if title.is_empty() {
        return Ok(());
    }
    colored(
        d,
        "\n\r`bright green`Enter Possible Answers (blank line when done)\n\r",
    )?;
    colored(d, "`dark green`   [------------------------------]\n\r")?;
    let mut answers = Vec::new();
    while answers.len() < 15 {
        colored(
            d,
            &format!("`bright green`{:2}: `dark green`", answers.len() + 1),
        )?;
        let answer = d.read_line(30)?;
        if answer.is_empty() {
            break;
        }
        answers.push(encoding.encode(&answer)?);
    }
    if answers.is_empty() {
        return Ok(());
    }
    colored(
        d,
        "\n\r`bright green`Should voters be able to add their own options? (Y/N) `dark green`",
    )?;
    let open = d.answer("YN")? == 'Y';
    d.print(if open { "Yes\n\r\n\r" } else { "No\n\r\n\r" })?;
    colored(
        d,
        "`bright green`Do you wish to save this new question? (Y/N) `dark green`",
    )?;
    if d.answer("YN")? == 'N' {
        return Ok(());
    }
    let Some(now) = date::now() else {
        d.print("Unable to represent the question creation time.\n\r")?;
        return wait(d);
    };
    let creator = creator_bytes(name, encoding)?;
    let record = new_question(&encoding.encode(&title)?, &answers, &creator, now, open)?;
    let saved = access(d, QUESTIONS, |data| {
        if data.len() == QUESTIONS.size * QUESTIONS.limit {
            return Ok(false);
        }
        data.extend_from_slice(&record);
        Ok(true)
    })?;
    if !saved {
        d.print(format_args!(
            "Cannot add another question, Vote is limited to {} questions.\n\r",
            QUESTIONS.limit
        ))?;
        return wait(d);
    }
    if d.logging_enabled()? {
        d.log(&format!("User adding questions: {title}"))?;
    }
    Ok(())
}

fn result_bar(count: u32, total: u32) -> (u64, u8) {
    let percent = u64::from(count) * 100 / u64::from(total);
    (percent, (percent.min(100) * 31 / 100) as u8)
}

fn results(d: &mut Door, q: &[u8], encoding: Encoding) -> Result<()> {
    d.clear_screen()?;
    let total = number(q, 616);
    if total == 0 {
        d.print("Nobody has voted on this question yet.\n\r")?;
        return wait(d);
    }
    // Caller text is literal, even if someone types color delimiters.
    colored(d, "`bright red`")?;
    d.print(encoding.decode(field(&q[..72])?)?)?;
    colored(d, "\n\r`dark red`")?;
    let raw = field(&q[624..660])?;
    let creator = match encoding.decode(raw) {
        Err(Error::Encoding) if encoding == Encoding::Utf8 => Encoding::Cp437.decode(raw)?,
        result => result?,
    };
    let created = number(q, 660);
    let stamp = match date::local(created) {
        Some(t) => format!(
            "{:.3} {:.3} {:2} {:02}:{:02}:{:02} {}",
            t.weekday().to_string(),
            t.month().to_string(),
            t.day(),
            t.hour(),
            t.minute(),
            t.second(),
            t.year()
        ),
        None => format!("epoch second {created} UTC"),
    };
    d.print(format_args!("Question created by {creator} on {stamp}\n\r"))?;
    colored(
        d,
        "`bright green`Response                        Votes  Percent  Graph\n\r`dark green`",
    )?;
    rule(d)?;
    let term = d.terminal()?;
    let bar = if term.ansi || term.avatar { '▄' } else { '=' };
    for i in 0..number(q, 552) as usize {
        let name = encoding.decode(field(&q[72 + 32 * i..104 + 32 * i])?)?;
        let count = number(q, 556 + 4 * i);
        let (percent, length) = result_bar(count, total);
        colored(d, "`dark green`")?;
        d.print(format_args!(
            "{name:<30.30}  {count:<5}  {percent:>3}%     "
        ))?;
        colored(d, "`bright white`")?;
        d.repeat(bar, length)?;
        d.print("\n\r")?;
    }
    colored(d, "`dark green`")?;
    rule(d)?;
    d.print(format_args!(
        "                         TOTAL: {total}\n\r\n\r"
    ))?;
    wait(d)
}

enum Response {
    Existing(usize),
    New(Vec<u8>),
}

fn answer(d: &mut Door, q: &[u8], encoding: Encoding) -> Result<Option<Response>> {
    let count = number(q, 552) as usize;
    let open = number(q, 620) == 1 && count < 15;
    loop {
        d.clear_screen()?;
        colored(d, "`bright red`")?;
        d.print(encoding.decode(field(&q[..72])?)?)?;
        d.print("\n\r\n\r")?;
        for i in 0..count {
            colored(d, &format!("`bright green`{}. `dark green`", i + 1))?;
            d.print(encoding.decode(field(&q[72 + 32 * i..104 + 32 * i])?)?)?;
            d.print("\n\r")?;
        }
        colored(d, "\n\r`bright white`Enter answer number, ")?;
        if open {
            d.print("[A] to add your own response, ")?;
        }
        colored(d, "[Q] to quit: `dark green`")?;
        let choice = d.read_line(2)?;
        d.print("\n\r")?;
        if choice.eq_ignore_ascii_case("q") {
            return Ok(None);
        }
        if open && choice.eq_ignore_ascii_case("a") {
            colored(d, "`bright green`Please enter your new answer:\n\r`dark green`[------------------------------]\n\r ")?;
            let text = d.read_line(30)?;
            if !text.is_empty() {
                return Ok(Some(Response::New(encoding.encode(&text)?)));
            }
        } else if let Ok(n) = choice.parse::<usize>() {
            if (1..=count).contains(&n) {
                return Ok(Some(Response::Existing(n - 1)));
            }
        }
        d.print("That is not a valid response.\n\r")?;
        wait(d)?;
    }
}

#[derive(Clone, Copy, PartialEq)]
enum View {
    Vote,
    Answered,
    All,
}

fn select(
    d: &mut Door,
    view: View,
    titles: &[(usize, String)],
    page: &mut usize,
) -> Result<Option<usize>> {
    const KEYS: &str = "123456789ABCDEFGH";
    if titles.is_empty() {
        d.print(match view {
            View::Vote => "\n\rYou have voted on all the questions.\n\r",
            View::Answered => "\n\rThere are no questions that you have voted on.\n\r",
            View::All => "\n\rThere are no questions.\n\r",
        })?;
        wait(d)?;
        return Ok(None);
    }
    // Voting can remove the final item on the current page.
    let pages = titles.len().div_ceil(KEYS.len());
    *page = (*page).min(pages - 1);
    loop {
        let start = *page * KEYS.len();
        let items = &titles[start..titles.len().min(start + KEYS.len())];
        heading(
            d,
            if view == View::Vote {
                "                              Vote On A Question"
            } else {
                "                                 View Results"
            },
        )?;
        for (key, (_, title)) in KEYS.chars().zip(items) {
            colored(d, &format!("`bright green`{key}.`dark green`"))?;
            d.print(format_args!(" {title}\n\r"))?;
        }
        colored(
            d,
            &format!(
                "\n\r`bright white`[Page {}]  Choose a question or",
                *page + 1
            ),
        )?;
        let mut choices = KEYS[..items.len()].to_owned();
        if *page + 1 < pages {
            d.print(" [N]ext page,")?;
            choices.push('N');
        }
        if *page > 0 {
            d.print(" [P]revious page,")?;
            choices.push('P');
        }
        d.print(" [Q]uit.\n\r")?;
        choices.push('Q');
        match d.answer(&choices)? {
            'Q' => return Ok(None),
            'N' => *page += 1,
            'P' => *page -= 1,
            key => return Ok(KEYS.find(key).map(|offset| items[offset].0)),
        }
    }
}

fn browse(
    d: &mut Door,
    caller: &[u8],
    encoding: Encoding,
    view: View,
    votes: &mut usize,
) -> Result<()> {
    let mut page = 0;
    loop {
        let flags = access(d, USERS, |users| {
            let start = find_user(users, caller)? + 36;
            Ok(users[start..start + QUESTIONS.limit].to_vec())
        })?;
        // Keep the file index even when the filtered list is re-numbered.
        let mut titles = Vec::new();
        access(d, QUESTIONS, |bytes| {
            for (index, row) in bytes.as_chunks::<{ QUESTIONS.size }>().0.iter().enumerate() {
                let visible = match view {
                    View::Vote => flags[index] == 0,
                    View::Answered => flags[index] != 0,
                    View::All => true,
                };
                if visible {
                    titles.push((index, encoding.decode(field(&row[..72])?)?));
                }
            }
            Ok(())
        })?;
        let Some(index) = select(d, view, &titles, &mut page)? else {
            return Ok(());
        };
        let mut row = access(d, QUESTIONS, |bytes| {
            bytes
                .as_chunks::<{ QUESTIONS.size }>()
                .0
                .get(index)
                .map(|row| row.to_vec())
                .ok_or(Error::InvalidParameter("question record"))
        })?;
        if view == View::Vote {
            let Some(response) = answer(d, &row, encoding)? else {
                return Ok(());
            };
            let Some(updated) = store::cast(d, caller, index, &row, response)? else {
                continue;
            };
            row = updated;
            *votes += 1;
        }
        results(d, &row, encoding)?;
    }
}

fn menu(d: &mut Door) -> Result<char> {
    const KEYS: &str = "VRADPEH";
    d.clear_screen()?;
    if let Some(key) = d.menu("VOTE", KEYS)? {
        return Ok(key);
    }
    colored(
        d,
        "`bright red`                     Vote - OpenDoors 6.00 example program\n\r`dark red`",
    )?;
    rule(d)?;
    colored(d, "\n\r\n\r`dark green`")?;
    for (key, title) in [
        ('V', "Vote on a question"),
        ('R', "View the results of question"),
        ('A', "Add a new question"),
        ('P', "Page system operator for chat"),
        ('E', "Exit door and return to the BBS"),
        ('H', "End call (hangup)"),
    ] {
        colored(
            d,
            &format!("                        [`bright green`{key}`dark green`] {title}\n\r\n\r"),
        )?;
    }
    let minutes = match d.time_remaining()? {
        TimeRemaining::Finite(t) => t.as_secs() / 60,
        _ => i16::MAX as u64,
    };
    colored(d, &format!("\n\r`bright white`Press the key corresponding to the option of your choice. ({minutes} mins)\n\r`dark green`"))?;
    d.answer(KEYS)
}

fn run(mut door: Door, results: View) -> Result<()> {
    let d = &mut door;
    let user = d.user()?;
    let caller = user.name_bytes();
    let encoding = d.terminal()?.encoding;
    for table in [USERS, QUESTIONS] {
        if let Err(error) = access(d, table, |_| Ok(())) {
            d.print(format_args!(
                "{} is not in the portable {}-byte {}record format.\n\r",
                table.path,
                table.size,
                if table.size == QUESTIONS.size {
                    "DOS "
                } else {
                    ""
                }
            ))?;
            if d.logging_enabled()? {
                d.log(&format!("Rejected incompatible {} format", table.path))?;
            }
            wait(d)?;
            return Err(error);
        }
    }
    if let Err(error) = access(d, USERS, |users| find_user(users, caller)) {
        d.print("Unable to access user file. File may be locked or full.\n\r")?;
        wait(d)?;
        return Err(error);
    }
    let mut votes = 0;
    let hangup = loop {
        let operation = match menu(d)? {
            'E' => {
                d.print("Returning to BBS, please wait...\n\r")?;
                break false;
            }
            'H' => {
                d.print("\n\rAre you sure you wish to hangup? (Y/N) ")?;
                if d.answer("YN")? == 'Y' {
                    break true;
                }
                continue;
            }
            'A' => add(d, &user.name, encoding),
            'P' => d.page_sysop(),
            'V' => browse(d, caller, encoding, View::Vote, &mut votes),
            'R' => browse(d, caller, encoding, results, &mut votes),
            _ => continue,
        };
        match operation {
            Err(Error::Io(error)) => {
                eprintln!("{error}");
                d.print("Unable to write to question file.\n\r")?;
                wait(d)?;
            }
            Err(Error::Timeout) => {
                d.print("Unable to access the question file.\n\r")?;
                wait(d)?;
            }
            other => other?,
        }
    };
    // Native callbacks must not call back into OpenDoors. Write the
    // summary here, just before either form of shutdown.
    if d.logging_enabled()? {
        d.log(&format!("User has voted on {votes} question(s)"))?;
    }
    if hangup {
        door.hangup()
    } else {
        door.finish()
    }
}

fn main() -> ExitCode {
    common::launch("Vote", |builder| {
        let results = Rc::new(Cell::new(View::Answered));
        let configured = results.clone();
        let door = builder
            .program("Vote", "Version 6.00")
            .copyright("Copyright 1991-1996 by Brian Pirie")
            .config_file(ConfigFile::Default)
            .on_config_line(move |keyword, value| {
                if keyword.eq_ignore_ascii_case("ViewUnanswered") {
                    if value.eq_ignore_ascii_case("Yes") {
                        configured.set(View::All);
                    } else if value.eq_ignore_ascii_case("No") {
                        configured.set(View::Answered);
                    }
                }
            })
            .multiple_personalities(cfg!(windows))
            .log_file("vote.log")
            .registry("VOTE.SYN")
            .init()?;
        run(door, results.get())
    })
}
