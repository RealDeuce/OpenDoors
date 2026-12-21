use crate::{EncodingErrors, Error, Result};
use std::ffi::c_char;

// CP437 bytes 0x80..=0xff. The lower half preserves control characters.
const HIGH: [char; 128] = [
    'Ç', 'ü', 'é', 'â', 'ä', 'à', 'å', 'ç', 'ê', 'ë', 'è', 'ï', 'î', 'ì', 'Ä', 'Å', 'É', 'æ', 'Æ',
    'ô', 'ö', 'ò', 'û', 'ù', 'ÿ', 'Ö', 'Ü', '¢', '£', '¥', '₧', 'ƒ', 'á', 'í', 'ó', 'ú', 'ñ', 'Ñ',
    'ª', 'º', '¿', '⌐', '¬', '½', '¼', '¡', '«', '»', '░', '▒', '▓', '│', '┤', '╡', '╢', '╖', '╕',
    '╣', '║', '╗', '╝', '╜', '╛', '┐', '└', '┴', '┬', '├', '─', '┼', '╞', '╟', '╚', '╔', '╩', '╦',
    '╠', '═', '╬', '╧', '╨', '╤', '╥', '╙', '╘', '╒', '╓', '╫', '╪', '┘', '┌', '█', '▄', '▌', '▐',
    '▀', 'α', 'ß', 'Γ', 'π', 'Σ', 'σ', 'µ', 'τ', 'Φ', 'Θ', 'Ω', 'δ', '∞', 'φ', 'ε', '∩', '≡', '±',
    '≥', '≤', '⌠', '⌡', '÷', '≈', '°', '∙', '·', '√', 'ⁿ', '²', '■', '\u{a0}',
];

pub(crate) fn encode(text: &str, errors: EncodingErrors) -> Result<Vec<u8>> {
    text.chars()
        .map(|ch| {
            if ch.is_ascii() {
                return Ok(ch as u8);
            }
            if let Some(index) = HIGH.iter().position(|c| *c == ch) {
                return Ok(128 + index as u8);
            }
            match errors {
                EncodingErrors::Strict => Err(Error::Encoding),
                EncodingErrors::Replace => Ok(b'?'),
            }
        })
        .collect()
}

pub(crate) fn character(byte: u8) -> char {
    if byte < 128 {
        byte as char
    } else {
        HIGH[(byte - 128) as usize]
    }
}

pub(super) fn field(bytes: &[c_char], utf8: bool, errors: EncodingErrors) -> Result<String> {
    let bytes: Vec<_> = bytes
        .iter()
        .take_while(|&&c| c != 0)
        .map(|&c| c as u8)
        .collect();
    if !utf8 {
        return Ok(bytes.into_iter().map(character).collect());
    }
    match errors {
        EncodingErrors::Strict => String::from_utf8(bytes).map_err(|_| Error::Encoding),
        EncodingErrors::Replace => Ok(String::from_utf8_lossy(&bytes).into_owned()),
    }
}

pub(super) fn fixed<const N: usize>(bytes: &[u8], name: &'static str) -> Result<[c_char; N]> {
    if bytes.len() >= N || bytes.contains(&0) {
        return Err(Error::InvalidParameter(name));
    }
    let mut field = [0; N];
    for (slot, &byte) in field.iter_mut().zip(bytes) {
        *slot = byte as c_char;
    }
    Ok(field)
}

pub(super) fn path_bytes(path: &std::path::Path) -> Result<&[u8]> {
    let bytes = path.as_os_str().as_encoded_bytes();
    // V6 uses narrow CRT paths. Arbitrary Windows Unicode paths cannot
    // be passed through this API without knowing the active ANSI codepage.
    if cfg!(windows) && !bytes.is_ascii() {
        return Err(Error::Encoding);
    }
    if bytes.is_empty() || bytes.contains(&0) {
        return Err(Error::InvalidParameter("path"));
    }
    Ok(bytes)
}

#[cfg(test)]
mod tests {
    use super::*;
    use EncodingErrors::{Replace, Strict};

    #[test]
    fn cp437_roundtrips_all_bytes() {
        for byte in 0..=255 {
            assert_eq!(
                encode(&character(byte).to_string(), Strict).unwrap(),
                [byte]
            );
        }
        assert_eq!(encode("é┌─┐", Strict).unwrap(), [0x82, 0xda, 0xc4, 0xbf]);
        assert!(matches!(encode("☃", Strict), Err(Error::Encoding)));
        assert_eq!(encode("☃", Replace).unwrap(), b"?");
    }

    #[test]
    fn native_strings_are_bounded() {
        let bytes = [0xff_u8 as c_char, 0, 65];
        assert_eq!(field(&bytes, false, Strict).unwrap(), "\u{a0}");
        assert_eq!(field(&bytes, true, Replace).unwrap(), "�");
        assert!(field(&bytes, true, Strict).is_err());
        assert_eq!(field(&[65; 3], true, Strict).unwrap(), "AAA");
        assert!(fixed::<2>(b"ab", "name").is_err());
        assert!(fixed::<3>(b"a\0", "name").is_err());
        assert_eq!(fixed::<3>(b"ab", "name").unwrap(), [97, 98, 0]);
    }

    #[cfg(unix)]
    #[test]
    fn byte_paths_are_preserved() {
        use std::os::unix::ffi::OsStrExt;
        let bytes = b"\xff.dat";
        let path = std::path::Path::new(std::ffi::OsStr::from_bytes(bytes));
        assert_eq!(path_bytes(path).unwrap(), bytes);
    }
}
