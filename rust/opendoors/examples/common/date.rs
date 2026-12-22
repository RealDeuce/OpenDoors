//! Store Unix seconds and use the host's local time at the recorded instant.
use time::{OffsetDateTime, UtcOffset};

pub fn now() -> Option<u32> {
    OffsetDateTime::now_utc().unix_timestamp().try_into().ok()
}

pub fn local(seconds: u32) -> Option<OffsetDateTime> {
    let instant = OffsetDateTime::from_unix_timestamp(seconds.into()).ok()?;
    let offset = UtcOffset::local_offset_at(instant).ok()?;
    Some(instant.to_offset(offset))
}
