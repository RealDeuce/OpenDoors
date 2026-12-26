#[test]
fn cannot_reclaim_the_same_native_instance() {
    use opendoors_sys::{try_claim_session, try_with_preinit};

    assert_eq!(
        try_with_preinit(|| {
            assert!(!try_claim_session());
            assert!(try_with_preinit(|| ()).is_none());
            std::thread::spawn(try_claim_session).join().unwrap()
        }),
        Some(false)
    );
    assert!(std::panic::catch_unwind(|| try_with_preinit(|| panic!("cancel"))).is_err());
    let claim = opendoors_sys::try_preinit_guard().unwrap();
    assert!(!try_claim_session());
    drop(claim);
    assert!(try_claim_session());
    assert!(!try_claim_session());
    assert!(try_with_preinit(|| ()).is_none());
}
