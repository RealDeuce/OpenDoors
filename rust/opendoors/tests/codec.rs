use opendoors::{Encoding, Result, Terminal};
#[test]
fn legacy_records_round_trip() -> Result<()> {
    assert_eq!(Terminal::fit_text(" A\0BC ", 2, None), "AB");
    assert_eq!(Terminal::fit_text("李明", 1, Some(b'?')), "?");
    assert_eq!(Terminal::fit_text(" é🔑\0Z", 2, None), "éZ");
    let bytes: Vec<u8> = (0..=255).collect();
    let text = Encoding::Cp437.decode(&bytes)?;
    assert_eq!(Encoding::Cp437.encode(&text)?, bytes);
    assert_eq!(Encoding::Utf8.encode("é")?, [0xc3, 0xa9]);
    assert_eq!(Encoding::Utf8.decode(&[0xc3, 0xa9])?, "é");
    assert!(Encoding::Utf8.decode(&[0xc3]).is_err());
    assert!(Encoding::Cp437.encode("🔑").is_err());
    assert_eq!(
        Encoding::Cp437.encode_with("é🔑\0!", Some(b'*')),
        b"\x82*\0!"
    );
    assert_eq!(Encoding::Cp437.encode_with("é🔑\0!", None), b"\x82\0!");
    assert_eq!(Encoding::Utf8.encode_with("🔑", None), "🔑".as_bytes());
    Ok(())
}
