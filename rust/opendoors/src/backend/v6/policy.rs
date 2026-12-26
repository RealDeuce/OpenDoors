use super::{sys, Session};
use crate::{
    DoorBuilder, Error, ExitLevels, ExitPolicy, Feature, PagePolicy, Paging, Result, SessionPolicy,
    StatusLine,
};
use std::time::Duration;

fn mask(feature: Feature) -> u16 {
    use Feature::*;
    (match feature {
        DropFiles => sys::DIS_INFOFILE,
        CarrierDetection => sys::DIS_CARRIERDETECT,
        TimeLimit => sys::DIS_TIMEOUT,
        LocalOverride => sys::DIS_LOCAL_OVERRIDE,
        DriverRate => sys::DIS_BPS_SETTING,
        LocalInput => sys::DIS_LOCAL_INPUT,
        OperatorKeys => sys::DIS_SYSOP_KEYS,
        DtrScript => sys::DIS_DTR_DISABLE,
        NamePrompt => sys::DIS_NAME_PROMPT,
    }) as u16
}
fn toggle(bits: u16, feature: Feature, on: bool) -> u16 {
    if on {
        bits & !mask(feature)
    } else {
        bits | mask(feature)
    }
}
unsafe fn apply_exit(ptr: *mut sys::tODControl, policy: ExitPolicy) {
    // SAFETY: Exclusive ownership during startup or a checked session call.
    unsafe {
        (*ptr).od_errorlevel = match policy.levels {
            Some(l) => [
                1,
                l.critical,
                l.carrier_lost,
                l.hangup,
                l.time_expired,
                l.inactivity,
                l.return_to_bbs,
                l.normal,
            ],
            None => [0, 1, 0, 0, 0, 0, 0, 0],
        };
        (*ptr).od_noexit = (!policy.terminate_on_automatic_exit).into();
    }
}
pub(super) unsafe fn startup(ptr: *mut sys::tODControl, config: &DoorBuilder) {
    // SAFETY: Validated options and the unique initialization claim.
    unsafe {
        apply_exit(ptr, config.exit);
        (*ptr).od_logfile_disable = config.log_disabled.into();
        if let Some(n) = config.capacity {
            (*ptr).od_in_buf_size = n + 1;
        }
        #[cfg(unix)]
        if config.host_managed_sighup {
            (*ptr).od_disable |= sys::DIS_SIGHUP as u16;
        }
        if config.wildcat_companions == Some(false) {
            (*ptr).od_disable |= sys::DIS_WILDCAT as u16;
        }
        if config.drop_file_writeback == Some(false) {
            (*ptr).od_disable |= sys::DIS_WRITEBACK as u16;
        }
        if config.initial_rip_clear == Some(false) {
            (*ptr).od_disable |= sys::DIS_RIP_CLEAR as u16;
        }
        #[cfg(unix)]
        if config.local_stdio == Some(true) {
            (*ptr).od_disable |= sys::DIS_REMOTE_STDIO as u16;
        }
        #[cfg(unix)]
        if config.disconnect_on_eof {
            (*ptr).od_disable |= sys::DIS_KEEP_ON_EOF as u16;
        }
        for &(feature, on) in &config.features {
            (*ptr).od_disable = toggle((*ptr).od_disable, feature, on);
        }
        if let Some(g) = config.graphics {
            (*ptr).user_ansi = g.ansi.into();
        }
        if let Some(policy) = config.policy {
            (*ptr).od_internal_debug = policy.diagnostics.into();
        }
    }
}

pub(super) fn status(code: i16) -> Result<StatusLine> {
    use StatusLine::*;
    [
        Normal, Alternate1, Alternate2, Alternate3, Alternate4, Alternate5, Alternate6, Alternate7,
        Hidden,
    ]
    .get(code as usize)
    .copied()
    .ok_or(Error::InvalidParameter("status line"))
}

impl Session {
    pub(crate) fn set_door_deadline(&mut self, deadline: Duration, warning: u32) -> Result<()> {
        let super::Wait::Until(seconds, ms) = super::Wait::until(deadline)? else {
            unreachable!()
        };
        // SAFETY: The session owns the native clock. Shutdown is checked on return.
        self.boolean("door deadline", || unsafe {
            sys::od_set_door_deadline(seconds, ms, warning)
        })
    }
    pub(crate) fn clear_door_deadline(&mut self) -> Result<()> {
        // SAFETY: The session serializes this operation.
        self.boolean("clear deadline", || unsafe {
            sys::od_clear_door_deadline()
        })
    }
    pub(crate) fn set_door_messages(
        &mut self,
        warning: Option<&str>,
        expiry: Option<&str>,
    ) -> Result<()> {
        use std::ffi::CString;
        let encode = |s: &str| {
            CString::new(crate::Encoding::Cp437.encode(s)?)
                .map_err(|_| Error::InvalidParameter("door message"))
        };
        let warning = warning.map(encode).transpose()?;
        let expiry = expiry.map(encode).transpose()?;
        // SAFETY: C copies both optional NUL-terminated strings during the call.
        self.boolean("door messages", || unsafe {
            sys::od_set_door_messages(
                warning.as_ref().map_or(std::ptr::null(), |s| s.as_ptr()),
                expiry.as_ref().map_or(std::ptr::null(), |s| s.as_ptr()),
            )
        })
    }
    pub(crate) fn effective_time(&mut self) -> Result<crate::TimeBudget> {
        let mut seconds = 0;
        // SAFETY: Native code only writes seconds during this call.
        let kind = self.call(|_| unsafe { sys::od_effective_time(&mut seconds) })?;
        Self::budget(kind, seconds)
    }
    pub(crate) fn sample_time(&mut self) -> Result<(crate::TimeBudget, Duration)> {
        let (mut seconds, mut at, mut ms) = (0, 0, 0);
        // SAFETY: All three outputs are live for this synchronous call.
        let kind = self.call(|_| unsafe { sys::od_sample_time(&mut seconds, &mut at, &mut ms) })?;
        Ok((
            Self::budget(kind, seconds)?,
            Duration::from_secs(at.into()) + Duration::from_millis(ms.into()),
        ))
    }

    fn budget(kind: i32, seconds: u32) -> Result<crate::TimeBudget> {
        use crate::TimeSource;
        let source = match kind as u32 {
            sys::OD_TIME_UNLIMITED => TimeSource::Unlimited,
            sys::OD_TIME_BBS => TimeSource::Bbs,
            sys::OD_TIME_STARTUP => TimeSource::Startup,
            sys::OD_TIME_HOST => TimeSource::Host,
            sys::OD_TIME_DOOR => TimeSource::Door,
            _ => return Err(Error::InvalidParameter("effective time")),
        };
        Ok(crate::TimeBudget {
            remaining: Duration::from_secs(seconds.into()),
            source,
        })
    }
    pub(crate) fn feature_enabled(&mut self, feature: Feature) -> Result<bool> {
        // SAFETY: Copy the live mask by value.
        self.call(|ptr| unsafe { (*ptr).od_disable & mask(feature) == 0 })
    }
    pub(crate) fn set_feature_enabled(&mut self, feature: Feature, on: bool) -> Result<()> {
        if matches!(
            feature,
            Feature::DropFiles | Feature::LocalOverride | Feature::DriverRate | Feature::NamePrompt
        ) {
            return Err(Error::InvalidParameter("startup-only feature"));
        }
        // SAFETY: Update just the requested runtime bit.
        self.call(|ptr| unsafe { (*ptr).od_disable = toggle((*ptr).od_disable, feature, on) })
    }
    pub(crate) fn input_capacity(&mut self) -> Result<u16> {
        // SAFETY: Read the queue size setting, including the default sentinel.
        self.call(|ptr| unsafe {
            match (*ptr).od_in_buf_size {
                0 => 255,
                n => n - 1,
            }
        })
    }
    pub(crate) fn withheld_time(&mut self) -> Result<Duration> {
        // SAFETY: Copy the startup deduction.
        self.call(|ptr| unsafe {
            Duration::from_secs((*ptr).od_maxtime_deduction.max(0) as u64 * 60)
        })
    }
    pub(crate) fn last_diagnostic(&mut self) -> Result<Option<i16>> {
        // SAFETY: Copy the transient diagnostic without clearing it.
        self.call(|ptr| unsafe {
            match (*ptr).od_error {
                0 => None,
                code => Some(code),
            }
        })
    }
    pub(crate) fn exit_policy(&mut self) -> Result<ExitPolicy> {
        // SAFETY: Read by value. No borrowed control data escapes.
        self.call(|ptr| unsafe {
            let [
                enabled,
                critical,
                carrier_lost,
                hangup,
                time_expired,
                inactivity,
                return_to_bbs,
                normal,
            ] = (*ptr).od_errorlevel;
            ExitPolicy {
                levels: (enabled != 0).then_some(ExitLevels {
                    critical,
                    carrier_lost,
                    hangup,
                    time_expired,
                    inactivity,
                    return_to_bbs,
                    normal,
                }),
                terminate_on_automatic_exit: (*ptr).od_noexit == 0,
            }
        })
    }
    pub(crate) fn set_exit_policy(&mut self, policy: ExitPolicy) -> Result<()> {
        // SAFETY: Exclusive live access. No callbacks run during assignment.
        self.call(|ptr| unsafe { apply_exit(ptr, policy) })
    }
    pub(crate) fn session_policy(&mut self) -> Result<SessionPolicy> {
        // SAFETY: All fields copied by value. Historical BOOLs can be tri-state.
        self.call(|ptr| unsafe {
            let policy = match (*ptr).od_okaytopage as u32 {
                sys::PAGE_DISABLE => PagePolicy::Never,
                sys::PAGE_ENABLE => PagePolicy::Always,
                sys::PAGE_USE_HOURS => PagePolicy::Hours,
                _ => return Err(Error::InvalidParameter("paging policy")),
            };
            let page = Paging {
                policy,
                start_minute: (*ptr).od_pagestartmin as u16,
                end_minute: (*ptr).od_pageendmin as u16,
                beep: Duration::from_secs((*ptr).od_page_len.into()),
                status: match (*ptr).od_page_statusline {
                    -1 => None,
                    n => Some(status(n)?),
                },
            };
            Ok(SessionPolicy {
                page,
                caller_keyboard: (*ptr).od_user_keyboard_on != 0,
                inactivity_suspended: (*ptr).od_disable_inactivity != 0,
                clear_on_exit: (*ptr).od_clear_on_exit != 0,
                always_clear: (*ptr).od_always_clear != 0,
                rip_window: (*ptr).od_default_rip_win != 0,
                full_color: (*ptr).od_full_color != 0,
                full_updates: (*ptr).od_full_put != 0,
                status_enabled: (*ptr).od_status_on != 0,
                diagnostics: (*ptr).od_internal_debug != 0,
            })
        })?
    }
    pub(crate) fn set_session_policy(&mut self, p: SessionPolicy) -> Result<()> {
        p.validate()?;
        // SAFETY: Validated scalar writes under the unique session borrow.
        self.call(|ptr| unsafe {
            (*ptr).od_okaytopage = match p.page.policy {
                PagePolicy::Never => sys::PAGE_DISABLE,
                PagePolicy::Always => sys::PAGE_ENABLE,
                PagePolicy::Hours => sys::PAGE_USE_HOURS,
            } as sys::BOOL;
            (*ptr).od_pagestartmin = p.page.start_minute as i16;
            (*ptr).od_pageendmin = p.page.end_minute as i16;
            (*ptr).od_page_len = p.page.beep.as_secs() as u8;
            (*ptr).od_page_statusline = p.page.status.map_or(-1, |s| s as i16);
            (*ptr).od_user_keyboard_on = p.caller_keyboard.into();
            (*ptr).od_disable_inactivity = p.inactivity_suspended.into();
            (*ptr).od_clear_on_exit = p.clear_on_exit.into();
            (*ptr).od_always_clear = p.always_clear.into();
            (*ptr).od_default_rip_win = p.rip_window.into();
            (*ptr).od_full_color = p.full_color.into();
            (*ptr).od_full_put = p.full_updates.into();
            (*ptr).od_status_on = p.status_enabled.into();
            (*ptr).od_internal_debug = p.diagnostics.into();
        })
    }
}
