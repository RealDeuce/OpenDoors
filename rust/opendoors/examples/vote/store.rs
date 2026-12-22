//! Keep every prompt outside a reservation. Only one V6 ticket may be
//! outstanding, so the two file replacements cannot form one transaction.
use super::{records::*, storage, Response};
use opendoors::{Door, Error, Result};
use std::time::Duration;

pub fn access<T>(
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

pub fn cast(
    d: &mut Door,
    caller: &[u8],
    index: usize,
    q: &[u8],
    response: Response,
) -> Result<Option<Vec<u8>>> {
    // Claim the vote under VoteUsers after prompting. Two sessions with
    // the same name must recheck this bit under the same reservation.
    let claimed = access(d, USERS, |users| {
        let pos = find_user(users, caller)? + 36 + index;
        if users[pos] != 0 {
            return Ok(false);
        }
        users[pos] = 1;
        Ok(true)
    })?;
    if !claimed {
        return Ok(None);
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
        let answer = match response {
            Response::Existing(index) => index,
            Response::New(text) => append_answer(row, &text)?,
        };
        increment(row, answer)?;
        let updated = row.to_vec();
        storage::replace(QUESTIONS.path, &bytes)?;
        committed = true;
        Ok(updated)
    });
    match result {
        Ok(updated) => Ok(Some(updated)),
        Err(error) => {
            // V6 permits one ticket. Recover a failed second file update
            // after releasing VoteQuestions. A crash can still split the pair.
            if !committed {
                if let Err(cleanup) = access(d, USERS, |users| {
                    let pos = find_user(users, caller)? + 36 + index;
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
