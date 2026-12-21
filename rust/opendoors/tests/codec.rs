use opendoors::{Encoding, Result};
#[test]
fn legacy_records_round_trip() -> Result<()> {
    let bytes: Vec<u8> = (0..=255).collect();
    let text = Encoding::Cp437.decode(&bytes)?;
    assert_eq!(Encoding::Cp437.encode(&text)?, bytes);
    assert_eq!(Encoding::Utf8.encode("é")?, [0xc3, 0xa9]);
    assert_eq!(Encoding::Utf8.decode(&[0xc3, 0xa9])?, "é");
    assert!(Encoding::Utf8.decode(&[0xc3]).is_err());
    assert!(Encoding::Cp437.encode("🔑").is_err());
    Ok(())
}
