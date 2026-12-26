use super::{sys, text, Session};
use crate::{
    DoorBuilder, Encoding, Error, Inactivity, LineSettings, Result, Terminal, TimeRemaining,
};
use std::{ffi::c_char, time::Duration};

/// Validate and encode all fallible settings before claiming native state.
pub(super) struct Setup {
    pub minutes: Option<i16>,
    pub username: Option<[c_char; 36]>,
    pub location: Option<[c_char; 26]>,
    pub bbs_name: Option<[c_char; 40]>,
    pub name: [c_char; 40],
    pub version: [c_char; 40],
    pub path: std::ffi::CString,
    pub maximum: u16,
    pub color_names: [[c_char; 33]; 12],
    pub log: Option<[c_char; 80]>,
    pub registry: Option<std::ffi::CString>,
    pub inactivity: Option<(i16, i16)>,
}

impl Setup {
    pub fn prepare(config: &DoorBuilder) -> Result<Self> {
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
            Some(path) => std::ffi::CString::new(text::path_bytes(path)?)
                .map_err(|_| Error::InvalidParameter("drop file"))?,
            None => std::ffi::CString::default(),
        };
        let mut color_names = [[0; 33]; 12];
        for (slot, name) in color_names.iter_mut().zip(&config.color_names) {
            if let Some(name) = name {
                let bytes = text::encode(&name.to_ascii_uppercase(), config.encoding_errors)?;
                *slot = text::fixed(&bytes, "color name")?;
            }
        }
        let caller = &config.launcher;
        let encode = |s: &String| text::encode(s, config.encoding_errors);
        Ok(Self {
            minutes: caller
                .time_left
                .map(|d| minutes(d, i16::MAX as u16).map(|m| m as i16))
                .transpose()?,
            username: caller
                .username
                .as_ref()
                .map(|s| text::fixed(&encode(s)?, "username"))
                .transpose()?,
            location: caller
                .location
                .as_ref()
                .map(|s| text::fixed(&encode(s)?, "location"))
                .transpose()?,
            bbs_name: caller
                .bbs_name
                .as_ref()
                .map(|s| text::fixed(&encode(s)?, "BBS name"))
                .transpose()?,
            color_names,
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
    pub(crate) fn physical_size(&mut self) -> Result<Option<(u16, u16)>> {
        let (mut w, mut h) = (0, 0);
        // SAFETY: The native call borrows both output words synchronously.
        self.call(|_| unsafe { (sys::od_physical_size(&mut w, &mut h) != 0).then_some((w, h)) })
    }

    pub(crate) fn screen_generation(&mut self) -> Result<(u32, u32)> {
        // SAFETY: The session owner serializes both queries.
        self.call(|_| unsafe { (sys::od_screen_generation(0), sys::od_screen_generation(1)) })
    }

    pub(crate) fn geometry(&mut self) -> Result<crate::Geometry> {
        let source = |value: u8| match u32::from(value) {
            sys::OD_SIZE_SUPPLIED => crate::SizeSource::Supplied,
            sys::OD_SIZE_DETECTED => crate::SizeSource::Detected,
            _ => crate::SizeSource::Assumed,
        };
        self.call(|_| {
            let mut g = std::mem::MaybeUninit::uninit();
            // SAFETY: The function fills all fields on success and retains no pointer.
            if unsafe { sys::od_get_geometry(g.as_mut_ptr()) } == 0 {
                return Err(Error::SessionEnded);
            }
            // SAFETY: The native call succeeded.
            let g = unsafe { g.assume_init() };
            Ok(crate::Geometry {
                columns: g.columns,
                rows: g.rows,
                page_length: g.page_length,
                column_source: source(g.column_source),
                row_source: source(g.row_source),
                page_source: source(g.page_source),
            })
        })?
    }
    pub(crate) fn terminal(&mut self) -> Result<Terminal> {
        // SAFETY: The active owner copies each field without taking references.
        self.call(|ptr| unsafe {
            Terminal {
                columns: (*ptr).user_screenwidth,
                rows: (*ptr).user_screen_length,
                ansi: (*ptr).user_ansi != 0,
                avatar: (*ptr).user_avatar != 0,
                rip: (*ptr).user_rip != 0,
                rip_version: (*ptr).user_rip_ver,
                eight_bit: sys::od_get_user_8bit() != 0,
                encoding: if (*ptr).od_cp437_to_utf8_out != 0 {
                    Encoding::Utf8
                } else {
                    Encoding::Cp437
                },
            }
        })
    }

    pub(crate) fn local_display_is_tty(&mut self) -> Result<bool> {
        // SAFETY: Active session, scalar query with no pointers.
        self.call(|_| unsafe { sys::od_local_display_is_tty() != 0 })
    }

    pub(crate) fn set_eight_bit(&mut self, enabled: bool) -> Result<()> {
        // SAFETY: Synchronous scalar setting on the active session.
        self.boolean("character framing", || unsafe {
            sys::od_set_user_8bit(enabled.into())
        })
    }

    pub(crate) fn set_ansi(&mut self, enabled: bool) -> Result<()> {
        // SAFETY: Exclusive session owner, byte assignment by value.
        self.call(|ptr| unsafe { (*ptr).user_ansi = enabled.into() })
    }

    pub(crate) fn set_avatar(&mut self, enabled: bool) -> Result<()> {
        // SAFETY: Exclusive session owner, byte assignment by value.
        self.call(|ptr| unsafe { (*ptr).user_avatar = enabled.into() })
    }

    pub(crate) fn set_rip(&mut self, enabled: bool) -> Result<()> {
        // SAFETY: Exclusive session owner, byte assignment by value.
        self.call(|ptr| unsafe { (*ptr).user_rip = enabled.into() })
    }

    pub(crate) fn autodetect(&mut self) -> Result<Terminal> {
        self.decoder.require_idle()?;
        // SAFETY: Synchronous probe on the active transport. V6 clears
        // the queue only if it actually runs a remote test.
        let probed = self.call(|ptr| unsafe {
            let probe = (*ptr).baud != 0 && ((*ptr).user_ansi == 0 || (*ptr).user_rip == 0);
            sys::od_autodetect(sys::DETECT_NORMAL as sys::INT);
            probe
        })?;
        if probed {
            self.decoder.after_cr = [false; 2];
        }
        self.terminal()
    }

    pub(crate) fn line_settings(&mut self) -> Result<LineSettings> {
        // SAFETY: Copy packed fields by value without borrowing native data.
        self.call(|ptr| unsafe {
            LineSettings {
                port: u16::try_from((*ptr).port).ok(),
                baud: (*ptr).baud,
                connect_speed: (*ptr).od_connect_speed,
                carrier_detection: (*ptr).od_disable & sys::DIS_CARRIERDETECT as sys::WORD == 0,
            }
        })
    }

    pub(crate) fn set_carrier_detection(&mut self, enabled: bool) -> Result<()> {
        // SAFETY: Exclusive owner. Preserve all other policy bits.
        self.call(|ptr| unsafe {
            let mask = sys::DIS_CARRIERDETECT as sys::WORD;
            if enabled {
                (*ptr).od_disable &= !mask;
            } else {
                (*ptr).od_disable |= mask;
            }
        })
    }

    pub(crate) fn set_dtr(&mut self, high: bool) -> Result<()> {
        // SAFETY: V6 owns the communication object and reports errors through od_error.
        self.command("DTR", || unsafe { sys::od_set_dtr(high.into()) })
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
        let custom = self.custom_warning();
        // SAFETY: V6 only reads the static fallback. A session-owned
        // warning takes precedence over the ten-second native default.
        self.call(|ptr| unsafe {
            (*ptr).od_inactivity = timeout;
            (*ptr).od_inactive_warning = warning;
            if !custom {
                (*ptr).od_inactivity_warning =
                    c"\r\nInactivity warning. Press a key to continue.\r\n"
                        .as_ptr()
                        .cast_mut();
            }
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
            .drop_file("a".repeat(160))
            .node(42)
            .inactivity_timeout(Duration::from_secs(11));
        let prepared = Setup::prepare(&config).unwrap();
        assert_eq!(prepared.path.as_bytes(), &[b'a'; 160]);
        assert_eq!(prepared.inactivity, Some((11, 10)));
        let local = config.local().inactivity_timeout(Duration::from_secs(10));
        let prepared = Setup::prepare(&local).unwrap();
        assert!(prepared.path.as_bytes().is_empty());
        assert_eq!(prepared.inactivity, Some((10, 0)));
        assert!(Setup::prepare(&local.program("", "1")).is_err());
    }
}
