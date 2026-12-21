#[test]
fn cannot_reclaim_the_same_native_instance() {
    assert!(opendoors_sys::try_claim_session());
    assert!(!opendoors_sys::try_claim_session());
}
