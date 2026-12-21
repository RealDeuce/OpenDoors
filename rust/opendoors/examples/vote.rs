mod common;
#[path = "vote/records.rs"]
mod records;
#[path = "common/storage.rs"]
mod storage;
#[cfg(test)]
#[path = "vote/tests.rs"]
mod tests;
use opendoors::{Door, Encoding, Error, Result};
use records::*;
use std::{
    process::ExitCode,
    time::{Duration, SystemTime, UNIX_EPOCH},
};

fn access<T>(
    d: &mut Door,
    table: Table,
    operation: impl FnOnce(&mut Vec<u8>) -> Result<T>,
) -> Result<T> {
    d.with_reservation(table.lock, Duration::from_secs(20), || {
        let previous = storage::load(table.path, table.size * table.limit)?;
        validate(&previous, table)?;
        let mut bytes = previous.clone();
        let result = operation(&mut bytes)?;
        if bytes != previous {
            validate(&bytes, table)?;
            storage::replace(table.path, &bytes)?;
        }
        Ok(result)
    })
}

fn add(d: &mut Door, caller: &[u8], encoding: Encoding) -> Result<()> {
    d.print("Question (blank cancels) > ")?;
    let question = encoding.encode(&d.read_line(70)?)?;
    if question.is_empty() {
        return Ok(());
    }
    let mut answers = Vec::new();
    while answers.len() < 15 {
        d.print(format_args!("Answer {} (blank ends) > ", answers.len() + 1))?;
        let answer = encoding.encode(&d.read_line(30)?)?;
        if answer.is_empty() {
            break;
        }
        answers.push(answer);
    }
    if answers.is_empty() {
        return Ok(());
    }
    d.print("Let voters add answers? [Y/N] ")?;
    let open = d.answer("YN")? == 'Y';
    d.print("\r\nSave this question? [Y/N] ")?;
    if d.answer("YN")? == 'N' {
        return Ok(());
    }
    let now = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .ok()
        .and_then(|t| u32::try_from(t.as_secs()).ok())
        .ok_or(Error::InvalidParameter("creation time"))?;
    let record = new_question(&question, &answers, caller, now, open)?;
    access(d, QUESTIONS, |data| {
        data.extend_from_slice(&record);
        Ok(())
    })?;
    d.log("Question added")?;
    d.println("\r\nQuestion saved")
}

fn show(d: &mut Door, q: &[u8], encoding: Encoding, results: bool) -> Result<()> {
    d.println(encoding.decode(field(&q[..72])?)?)?;
    for i in 0..number(q, 552) as usize {
        let name = encoding.decode(field(&q[72 + 32 * i..104 + 32 * i])?)?;
        let count = number(q, 556 + 4 * i);
        if results {
            d.println(format_args!("  {}. {name}   {count}", i + 1))?;
        } else {
            d.println(format_args!("  {}. {name}", i + 1))?;
        }
    }
    if results {
        d.println(format_args!("Total {}", number(q, 616)))?;
    }
    Ok(())
}

fn select(d: &mut Door, encoding: Encoding) -> Result<Option<(usize, Vec<u8>)>> {
    let questions = access(d, QUESTIONS, |q| Ok(q.clone()))?;
    if questions.is_empty() {
        d.println("No questions yet.")?;
        return Ok(None);
    }
    for (i, q) in questions
        .as_chunks::<{ QUESTIONS.size }>()
        .0
        .iter()
        .enumerate()
    {
        d.println(format_args!(
            "{}. {}",
            i + 1,
            encoding.decode(field(&q[..72])?)?
        ))?;
    }
    d.print("Question number (blank cancels) > ")?;
    let Some(index) = d
        .read_line(3)?
        .parse::<usize>()
        .ok()
        .and_then(|n| n.checked_sub(1))
    else {
        return Ok(None);
    };
    Ok(questions
        .as_chunks::<{ QUESTIONS.size }>()
        .0
        .get(index)
        .map(|q| (index, q.to_vec())))
}

fn vote(d: &mut Door, caller: &[u8], encoding: Encoding, index: usize, q: &[u8]) -> Result<()> {
    let flag =
        |users: &mut Vec<u8>| -> Result<usize> { Ok(find_user(users, caller)? + 36 + index) };
    if access(d, USERS, |users| {
        let pos = flag(users)?;
        Ok(users[pos] != 0)
    })? {
        return d.println("Already voted");
    }
    show(d, q, encoding, false)?;
    let open = number(q, 620) == 1 && number(q, 552) < 15;
    if open {
        d.println("[A]dd your own answer")?;
    }
    d.print("Answer number (blank cancels) > ")?;
    let choice = d.read_line(2)?;
    let mut extra = None;
    let answer = if open && choice.eq_ignore_ascii_case("a") {
        d.print("New answer > ")?;
        let text = d.read_line(30)?;
        if text.is_empty() {
            return Ok(());
        }
        extra = Some(encoding.encode(&text)?);
        0
    } else if let Some(n) = choice
        .parse::<usize>()
        .ok()
        .filter(|n| *n > 0 && *n <= number(q, 552) as usize)
    {
        n - 1
    } else {
        return Ok(());
    };

    // Claim the vote under VoteUsers after prompting. Two sessions with
    // the same name must recheck this bit under the same reservation.
    let claimed = access(d, USERS, |users| {
        let pos = flag(users)?;
        if users[pos] != 0 {
            return Ok(false);
        }
        users[pos] = 1;
        Ok(true)
    })?;
    if !claimed {
        return d.println("Already voted");
    }
    let mut committed = false;
    let result = d.with_reservation(QUESTIONS.lock, Duration::from_secs(20), || {
        let mut bytes = storage::load(QUESTIONS.path, QUESTIONS.size * QUESTIONS.limit)?;
        validate(&bytes, QUESTIONS)?;
        let row = bytes
            .as_chunks_mut::<{ QUESTIONS.size }>()
            .0
            .get_mut(index)
            .ok_or(Error::InvalidParameter("question record"))?;
        if row[..72] != q[..72] {
            return Err(Error::InvalidParameter("changed question"));
        }
        let answer = if let Some(text) = extra {
            append_answer(row, &text)?
        } else {
            answer
        };
        increment(row, answer)?;
        let updated = row.to_vec();
        storage::replace(QUESTIONS.path, &bytes)?;
        committed = true;
        Ok(updated)
    });
    match result {
        Ok(updated) => {
            d.log("Vote recorded")?;
            d.println("Vote recorded")?;
            show(d, &updated, encoding, true)
        }
        Err(error) => {
            // V6 permits one ticket. Recover a failed second file update
            // after releasing VoteQuestions. A crash can still split the pair.
            if !committed {
                if let Err(cleanup) = access(d, USERS, |users| {
                    let pos = flag(users)?;
                    users[pos] = 0;
                    Ok(())
                }) {
                    return Err(Error::Cleanup {
                        application: Box::new(error),
                        cleanup: Box::new(cleanup),
                    });
                }
            }
            Err(error)
        }
    }
}

fn run(d: &mut Door) -> Result<()> {
    let user = d.user()?;
    let caller = user.name_bytes();
    let encoding = d.terminal()?.encoding;
    access(d, QUESTIONS, |_| Ok(()))?;
    access(d, USERS, |users| find_user(users, caller))?;
    loop {
        const KEYS: &str = "AVRPE";
        let key = match d.menu("VOTE", KEYS)? {
            Some(k) => k,
            None => {
                d.println("Vote   [A]dd  [V]ote  [R]esults  [P]age operator  [E]xit")?;
                d.answer(KEYS)?
            }
        };
        match key {
            'E' => return Ok(()),
            'A' => add(d, caller, encoding)?,
            'P' => d.page_sysop()?,
            _ => {
                if let Some((index, q)) = select(d, encoding)? {
                    if key == 'R' {
                        show(d, &q, encoding, true)?
                    } else {
                        vote(d, caller, encoding, index, &q)?
                    }
                }
            }
        }
    }
}

fn main() -> ExitCode {
    common::launch("Vote", |builder| {
        builder.log_file("vote.log").registry("VOTE.SYN").run(run)
    })
}
