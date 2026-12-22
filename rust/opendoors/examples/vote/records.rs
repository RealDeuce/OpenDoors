//! Byte layout shared with examples/ex_votio.c. Preserve unused bytes
//! in existing records, including padding after the first terminator.
use opendoors::{Encoding, Error, Result};

#[derive(Clone, Copy)]
pub struct Table {
    pub path: &'static str,
    pub lock: &'static str,
    pub size: usize,
    pub limit: usize,
}
pub const USERS: Table = Table {
    path: "vote.usr",
    lock: "VoteUsers",
    size: 236,
    limit: 30000,
};
pub const QUESTIONS: Table = Table {
    path: "vote.qst",
    lock: "VoteQuestions",
    size: 664,
    limit: 200,
};

fn bad() -> Error {
    Error::InvalidParameter("Vote record")
}
pub fn field(bytes: &[u8]) -> Result<&[u8]> {
    let end = bytes.iter().position(|&b| b == 0).ok_or_else(bad)?;
    Ok(&bytes[..end])
}
fn store(dst: &mut [u8], src: &[u8]) -> Result<()> {
    if src.len() >= dst.len() || src.contains(&0) {
        return Err(bad());
    }
    dst.fill(0);
    dst[..src.len()].copy_from_slice(src);
    Ok(())
}
pub fn number(data: &[u8], offset: usize) -> u32 {
    u32::from_le_bytes(
        data[offset..offset + 4]
            .try_into()
            .expect("validated record width"),
    )
}
pub fn put(data: &mut [u8], offset: usize, value: u32) {
    data[offset..offset + 4].copy_from_slice(&value.to_le_bytes());
}
pub fn validate(data: &[u8], table: Table) -> Result<()> {
    if !data.len().is_multiple_of(table.size) || data.len() > table.limit * table.size {
        return Err(bad());
    }
    for row in data.chunks_exact(table.size) {
        if table.size == USERS.size {
            field(&row[..36])?;
            if row[36..].iter().any(|&b| b > 1) {
                return Err(bad());
            }
        } else {
            field(&row[..72])?;
            field(&row[624..660])?;
            let count = number(row, 552);
            if count > 15 || number(row, 620) > 1 {
                return Err(bad());
            }
            for slot in row[72..552].as_chunks::<32>().0.iter().take(count as usize) {
                field(slot)?;
            }
        }
    }
    Ok(())
}

pub fn find_user(data: &mut Vec<u8>, name: &[u8]) -> Result<usize> {
    for (index, row) in data.as_chunks::<{ USERS.size }>().0.iter().enumerate() {
        if field(&row[..36])? == name {
            return Ok(index * USERS.size);
        }
    }
    let offset = data.len();
    if offset >= USERS.limit * USERS.size {
        return Err(bad());
    }
    let mut user = [0u8; 236];
    store(&mut user[..36], name)?;
    data.extend_from_slice(&user);
    Ok(offset)
}

pub fn creator_bytes(name: &str, encoding: Encoding) -> Result<Vec<u8>> {
    let mut bytes = Vec::new();
    for ch in name.chars() {
        let encoded = match encoding.encode(ch.encode_utf8(&mut [0; 4])) {
            Ok(data) => data,
            Err(Error::Encoding) => vec![b'?'],
            Err(error) => return Err(error),
        };
        if bytes.len() + encoded.len() > 35 {
            break;
        }
        bytes.extend(encoded);
    }
    Ok(bytes)
}

pub fn new_question(
    title: &[u8],
    answers: &[Vec<u8>],
    creator: &[u8],
    created: u32,
    open: bool,
) -> Result<[u8; 664]> {
    let mut row = [0; 664];
    store(&mut row[..72], title)?;
    store(&mut row[624..660], creator)?;
    put(&mut row, 660, created);
    if answers.is_empty() {
        return Err(bad());
    }
    put(&mut row, 620, 1);
    for text in answers {
        append_answer(&mut row, text)?;
    }
    put(&mut row, 620, open.into());
    Ok(row)
}
pub fn append_answer(row: &mut [u8], text: &[u8]) -> Result<usize> {
    let count = number(row, 552);
    if count >= 15 || number(row, 620) != 1 {
        return Err(bad());
    }
    let index = count as usize;
    store(&mut row[72 + index * 32..104 + index * 32], text)?;
    put(row, 556 + 4 * index, 0);
    put(row, 552, count + 1);
    Ok(index)
}
pub fn increment(row: &mut [u8], answer: usize) -> Result<()> {
    if answer >= number(row, 552) as usize {
        return Err(bad());
    }
    let offset = 556 + answer * 4;
    let count = number(row, offset).checked_add(1).ok_or_else(bad)?;
    let total = number(row, 616).checked_add(1).ok_or_else(bad)?;
    put(row, offset, count);
    put(row, 616, total);
    Ok(())
}
