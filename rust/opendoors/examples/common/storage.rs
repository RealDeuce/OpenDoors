use std::{
    fs::{self, OpenOptions},
    io::{self, Read, Write},
    path::Path,
};

/// Read a bounded file with absence representing a fresh installation.
pub fn load(path: &str, max: usize) -> io::Result<Vec<u8>> {
    let file = match fs::File::open(path) {
        Ok(f) => f,
        Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(Vec::new()),
        Err(e) => return Err(e),
    };
    let mut bytes = Vec::new();
    file.take(max as u64 + 1).read_to_end(&mut bytes)?;
    if bytes.len() > max {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            "record limit exceeded",
        ));
    }
    Ok(bytes)
}

/// Called under the same reservation as the read. Never replace the last
/// good copy on a short write, or clobber an existing staging file.
pub fn replace(path: &str, bytes: &[u8]) -> io::Result<()> {
    let staging = format!("{path}.new");
    let mut file = OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(&staging)?;
    let result = file.write_all(bytes).and_then(|_| file.sync_all());
    drop(file);
    let result = result.and_then(|_| fs::rename(Path::new(&staging), path));
    if result.is_err() {
        let _ = fs::remove_file(staging);
    }
    result
}
