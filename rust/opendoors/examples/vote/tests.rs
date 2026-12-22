use super::*;
#[test]
fn creator_encoding() -> Result<()> {
    assert_eq!(creator_bytes("José🙂", Encoding::Cp437)?, b"Jos\x82?");
    for n in [33, 34] {
        let name = "x".repeat(n) + "é";
        let bytes = creator_bytes(&name, Encoding::Utf8)?;
        assert_eq!(bytes.len(), if n == 33 { 35 } else { 34 });
        assert!(std::str::from_utf8(&bytes).is_ok());
    }
    Ok(())
}

#[test]
fn c_record_offsets_and_boundaries() -> Result<()> {
    let mut bytes = new_question(
        b"Test",
        &[b"First".to_vec(), b"Second".to_vec()],
        b"A",
        0x01020304,
        true,
    )?;
    assert_eq!(bytes.len(), 664);
    assert_eq!(&bytes[..5], b"Test\0");
    assert_eq!(&bytes[72..78], b"First\0");
    assert_eq!(&bytes[104..111], b"Second\0");
    assert_eq!(&bytes[552..556], &[2, 0, 0, 0]);
    assert_eq!(number(&bytes, 620), 1);
    assert_eq!(&bytes[624..626], b"A\0");
    assert_eq!(&bytes[660..], &[4, 3, 2, 1]);
    increment(&mut bytes, 1)?;
    assert_eq!(number(&bytes, 560), 1);
    assert_eq!(number(&bytes, 616), 1);
    assert!(increment(&mut bytes, 2).is_err());
    put(&mut bytes, 616, u32::MAX);
    assert!(increment(&mut bytes, 0).is_err());
    assert_eq!(number(&bytes, 556), 0);
    assert!(validate(&bytes[..663], QUESTIONS).is_err());
    put(&mut bytes, 552, 16);
    assert!(validate(&bytes, QUESTIONS).is_err());
    assert!(new_question(&[65; 72], &[], b"A", 0, false).is_err());
    Ok(())
}
#[test]
fn exact_user_names_and_valid_flags() -> Result<()> {
    let mut users = Vec::new();
    assert_eq!(find_user(&mut users, b"Ada")?, 0);
    users[4] = b'X';
    assert_eq!(find_user(&mut users, b"Ada")?, 0);
    assert_eq!(find_user(&mut users, b"ada")?, 236);
    assert_eq!(users.len(), 472);
    assert!(validate(&users[..471], USERS).is_err());
    users[36] = 2;
    assert!(validate(&users, USERS).is_err());
    users[..36].fill(b'A');
    assert!(validate(&users, USERS).is_err());
    Ok(())
}

#[test]
fn results_use_whole_percentages_and_a_31_column_bar() {
    assert_eq!(result_bar(1, 3), (33, 10));
    assert_eq!(result_bar(2, 3), (66, 20));
    assert_eq!(result_bar(u32::MAX, u32::MAX), (100, 31));
}
