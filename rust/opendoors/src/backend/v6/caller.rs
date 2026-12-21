use super::{sys, text, Session};
use crate::{
    DoorBuilder, Encoding, Error, Inactivity, Result, SystemInfo, Terminal, TimeRemaining, User,
    UserId,
};
use std::{
    ffi::{c_char, CStr},
    time::Duration,
};

/// Validate and encode all fallible settings before claiming native state.
pub(super) struct Setup {
    pub name: [c_char; 40],
    pub version: [c_char; 40],
    pub path: [c_char; 60],
    pub maximum: u16,
    pub log: Option<[c_char; 80]>,
    pub registry: Option<std::ffi::CString>,
    pub inactivity: Option<(i16, i16)>,
}

impl Setup {
    pub fn prepare(config: &DoorBuilder) -> Result<Self> {
        if config.node == Some(0) {
            return Err(Error::InvalidParameter("node"));
        }
        let (name, version) = if let Some((name, version)) = &config.program {
            if name.is_empty() {
                return Err(Error::InvalidParameter("program name"));
            }
            (
                text::fixed(&text::encode(name, config.encoding_errors)?, "program name")?,
                text::fixed(
                    &text::encode(version, config.encoding_errors)?,
                    "program version",
                )?,
            )
        } else {
            ([0; 40], [0; 40])
        };
        let path = match &config.drop_file {
            Some(path) => text::fixed(text::path_bytes(path)?, "drop file")?,
            None => [0; 60],
        };
        Ok(Self {
            name,
            version,
            path,
            log: config
                .log_file
                .as_deref()
                .map(|p| text::fixed(text::path_bytes(p)?, "log path"))
                .transpose()?,
            registry: config
                .registry
                .as_deref()
                .map(|p| {
                    std::ffi::CString::new(text::path_bytes(p)?)
                        .map_err(|_| Error::InvalidParameter("registry"))
                })
                .transpose()?,
            maximum: minutes(config.max_time, 1440)?,
            inactivity: config.inactivity.map(intervals).transpose()?,
        })
    }
}

fn minutes(duration: Duration, max: u16) -> Result<u16> {
    if duration.subsec_nanos() != 0
        || !duration.as_secs().is_multiple_of(60)
        || duration.as_secs() / 60 > u64::from(max)
    {
        return Err(Error::InvalidParameter("whole-minute balance"));
    }
    Ok((duration.as_secs() / 60) as u16)
}

fn intervals(policy: Inactivity) -> Result<(i16, i16)> {
    if policy.warning > policy.timeout
        || policy.timeout.subsec_nanos() != 0
        || policy.warning.subsec_nanos() != 0
        || policy.timeout.as_secs() > i16::MAX as u64
    {
        return Err(Error::InvalidParameter("inactivity policy"));
    }
    Ok((
        policy.timeout.as_secs() as i16,
        policy.warning.as_secs() as i16,
    ))
}

impl Session {
    pub(crate) fn user(&mut self) -> Result<User> {
        let errors = self.errors;
        // SAFETY: Copy the bounded native arrays by value before obtaining
        // the transient ID pointer, and copy that NUL-terminated key immediately.
        self.call(|ptr| unsafe {
            let utf8 = (*ptr).od_info_type == sys::BBSDEVDRP as u8;
            let name_bytes = (*ptr)
                .user_name
                .into_iter()
                .take_while(|&b| b != 0)
                .map(|b| b as u8)
                .collect();
            let name = text::field(&(*ptr).user_name, utf8, errors)?;
            let alias = text::field(&(*ptr).user_handle, utf8, errors)?;
            let location = text::field(&(*ptr).user_location, utf8, errors)?;
            let security = (*ptr).user_security;
            let key = sys::od_get_user_id();
            let id = if key.is_null() {
                None
            } else {
                let bytes = CStr::from_ptr(key).to_bytes();
                (!bytes.is_empty()).then(|| UserId(bytes.to_vec()))
            };
            Ok(User {
                id,
                name_bytes,
                name,
                alias,
                location,
                security,
            })
        })?
    }

    pub(crate) fn system(&mut self) -> Result<SystemInfo> {
        let errors = self.errors;
        // SAFETY: The byte arrays are alignment one even on packed targets.
        // No native call occurs while borrowing them.
        self.call(|ptr| unsafe {
            let utf8 = (*ptr).od_info_type == sys::BBSDEVDRP as u8;
            Ok(SystemInfo {
                name: text::field(&(*ptr).system_name, utf8, errors)?,
                sysop: text::field(&(*ptr).sysop_name, utf8, errors)?,
                node: (*ptr).od_node,
            })
        })?
    }

    pub(crate) fn terminal(&mut self) -> Result<Terminal> {
        // SAFETY: The active owner copies each field without taking references.
        self.call(|ptr| unsafe {
            Terminal {
                columns: (*ptr).user_screenwidth.into(),
                rows: (*ptr).user_screen_length,
                ansi: (*ptr).user_ansi != 0,
                rip: (*ptr).user_rip != 0,
                encoding: if (*ptr).od_cp437_to_utf8_out != 0 {
                    Encoding::Utf8
                } else {
                    Encoding::Cp437
                },
            }
        })
    }

    pub(crate) fn time_remaining(&mut self) -> Result<TimeRemaining> {
        // SAFETY: The live counter is copied by value during exclusive access.
        let count = self.call(|ptr| unsafe { (*ptr).user_timelimit })?;
        Ok(match count {
            i16::MAX => TimeRemaining::AtMaximum,
            n => TimeRemaining::Finite(Duration::from_secs(n.max(0) as u64 * 60)),
        })
    }

    pub(crate) fn set_time_remaining(&mut self, duration: Duration) -> Result<()> {
        // SAFETY: The exclusive owner preserves space for the native adjustment
        // on exit. The full counter value is reserved for the native sentinel.
        self.call(|ptr| unsafe {
            let deduction = (*ptr).od_maxtime_deduction.max(0);
            let max = (i16::MAX - deduction).min(i16::MAX - 1);
            (*ptr).user_timelimit = minutes(duration, max as u16)? as i16;
            Ok(())
        })?
    }

    pub(crate) fn inactivity(&mut self) -> Result<Inactivity> {
        // SAFETY: The exclusive owner copies both fields by value.
        self.call(|ptr| unsafe {
            Inactivity::new(
                Duration::from_secs((*ptr).od_inactivity.max(0) as u64),
                Duration::from_secs((*ptr).od_inactive_warning.max(0) as u64),
            )
        })
    }

    pub(crate) fn set_inactivity(&mut self, policy: Inactivity) -> Result<()> {
        self.apply_inactivity(intervals(policy)?)
    }

    pub(super) fn apply_inactivity(&mut self, (timeout, warning): (i16, i16)) -> Result<()> {
        // SAFETY: The warning text is read-only in V6 and has static lifetime.
        // The native default message always says ten seconds.
        self.call(|ptr| unsafe {
            (*ptr).od_inactivity = timeout;
            (*ptr).od_inactive_warning = warning;
            (*ptr).od_inactivity_warning = c"\r\nInactivity warning. Press a key to continue.\r\n"
                .as_ptr()
                .cast_mut();
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn duration_limits() {
        assert_eq!(minutes(Duration::ZERO, 0).unwrap(), 0);
        assert_eq!(minutes(Duration::from_secs(86400), 1440).unwrap(), 1440);
        assert!(minutes(Duration::from_secs(59), 1440).is_err());
        assert!(intervals(Inactivity::new(
            Duration::from_secs(2),
            Duration::from_millis(1)
        ))
        .is_err());
        assert_eq!(intervals(Inactivity::DISABLED).unwrap(), (0, 0));
    }

    #[test]
    fn settings_are_prepared_before_native_start() {
        let config = DoorBuilder::default()
            .drop_file("a".repeat(59))
            .node(42)
            .inactivity_timeout(Duration::from_secs(11));
        let prepared = Setup::prepare(&config).unwrap();
        assert_eq!(prepared.path[59], 0);
        assert_eq!(prepared.inactivity, Some((11, 10)));
        let local = config.local().inactivity_timeout(Duration::from_secs(10));
        let prepared = Setup::prepare(&local).unwrap();
        assert_eq!(prepared.path, [0; 60]);
        assert_eq!(prepared.inactivity, Some((10, 0)));
        assert!(Setup::prepare(&local.program("", "1")).is_err());
    }
}
