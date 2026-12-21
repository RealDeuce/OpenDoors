use opendoors::Error;
use std::error::Error as _;

#[test]
fn errors_retain_causes_and_native_diagnostics() {
    let io = Error::from(std::io::Error::other("bad file"));
    assert_eq!(io.source().unwrap().to_string(), "bad file");
    let native = Error::Native {
        operation: "read",
        code: 42,
    };
    assert!(native.to_string().contains("42"));
    assert!(native.to_string().contains("read"));
    let combined = Error::Cleanup {
        application: Box::new(io),
        cleanup: Box::new(native),
    };
    assert!(combined.to_string().contains("bad file"));
    assert!(combined.to_string().contains("read"));
}

#[test]
fn reservation_cleanup_does_not_claim_shutdown() {
    let error = Error::Cleanup {
        application: Box::new(Error::Encoding),
        cleanup: Box::new(Error::InvalidParameter("release reservation")),
    };
    let description = error.to_string();
    assert!(description.contains("release reservation"));
    assert!(!description.contains("shutdown"));
}
