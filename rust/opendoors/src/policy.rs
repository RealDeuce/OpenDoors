use crate::{Door, DoorBuilder, Error, Result};
use std::time::Duration;

/// Outcome of returning caller data to the BBS.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
#[repr(u8)]
pub enum WritebackIssue {
    /// No reported failure, including skipped updates.
    None,
    /// The primary or companion disappeared or changed.
    Stale,
    /// Other drop-file return failure.
    Io,
}

/// Owned snapshot of a completed drop-file return.
#[derive(Clone, Debug, Eq, PartialEq)]
pub struct WritebackInfo {
    /// Native code, as returned by [writeback_error].
    pub code: i32,
    /// Failure category.
    pub issue: WritebackIssue,
    /// Affected host path when available.
    pub path: Option<std::path::PathBuf>,
    /// C runtime errno when available.
    pub system_error: Option<i32>,
}

/// Read the accounting outcome after explicit or automatic shutdown.
pub fn writeback_info() -> Option<WritebackInfo> {
    crate::backend::writeback_info()
}

/// Unix stream behavior after consuming all buffered input.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub enum EofPolicy {
    /// Use normal carrier detection for the selected connection.
    #[default]
    ConnectionDefault,
    /// End the session on EOF even when classified as local.
    Disconnect,
}

/// Clock that currently determines the available time.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
#[repr(u8)]
pub enum TimeSource {
    /// No active time limit.
    Unlimited = 0,
    /// The caller's minute balance.
    Bbs = 1,
    /// A startup cap is withholding BBS minutes.
    Startup = 2,
    /// The host deadline or second allowance.
    Host = 3,
    /// A runtime door deadline.
    Door = 4,
}

/// Effective time at the instant of the query.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct TimeBudget {
    /// Remaining time rounded up to seconds. Zero for unlimited.
    pub remaining: Duration,
    /// Check this before interpreting zero as expiration.
    pub source: TimeSource,
}

/// What initiated native shutdown, independent of configured exit levels.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
#[repr(u8)]
pub enum ExitReason {
    /// The application requested shutdown, including normal scope cleanup.
    Explicit = 0,
    /// The caller disconnected.
    CarrierLost = 1,
    /// An operator requested a disconnect.
    Hangup = 2,
    /// The caller ran out of time.
    TimeExpired = 3,
    /// The caller exceeded the inactivity limit.
    Inactivity = 4,
    /// The operator returned the caller to the BBS.
    ReturnToBbs = 5,
    /// The independent allowance installed by [Door::set_door_time_limit] expired.
    DoorLimit = 6,
    /// The native library reported an unrecognized reason.
    Unknown = 255,
}

/// Immutable values captured immediately before the exit hook runs.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct ExitInfo {
    /// Cause of shutdown.
    pub reason: ExitReason,
    /// Requested native errorlevel, including any configured mapping.
    pub errorlevel: i32,
    /// Whether shutdown requested a disconnect.
    pub hangup: bool,
    /// Remaining minutes after restoring time withheld by the door.
    pub minutes_remaining: i16,
    /// Session ANSI flag.
    pub ansi: bool,
    /// Session RIP flag.
    pub rip: bool,
}

/// Read the process's shutdown snapshot, including from a before-exit hook
/// or after consuming the door. Returns `None` until shutdown starts.
/// This reads a saved copy and never enters the native session.
pub fn exit_info() -> Option<ExitInfo> {
    crate::backend::exit_info()
}

/// Native drop-file error number after shutdown, including carrier loss.
/// Returns None until accounting finishes. Zero means no failure, including
/// skipped writeback. This is independent of [exit_info].
pub fn writeback_error() -> Option<i32> {
    crate::backend::writeback_error()
}

/// Defaults for a session without a launcher-supplied graphics mode.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub struct Graphics {
    /// Enable ANSI escape sequences.
    pub ansi: bool,
    /// Enable AVATAR control sequences.
    pub avatar: bool,
    /// Enable Remote Imaging Protocol graphics.
    pub rip: bool,
}

/// Independent OpenDoors feature switches. The startup-only switches are
/// immutable after initialization.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Feature {
    /// Discover and load a drop file at startup.
    DropFiles,
    /// Monitor the remote carrier and respond to disconnects.
    CarrierDetection,
    /// End the session when the BBS time balance expires.
    TimeLimit,
    /// Let a zero rate reported at startup select local mode.
    LocalOverride,
    /// Set a FOSSIL driver rate during startup.
    DriverRate,
    /// Accept ordinary local keys into the caller queue.
    LocalInput,
    /// Allow operator commands. Disabling these also blocks ordinary local keys.
    OperatorKeys,
    /// Run the Win32 modem shutdown script for an owned serial port.
    DtrScript,
    /// Ask for the caller name at startup when needed.
    NamePrompt,
}

/// Exit codes used by V6 for library-initiated shutdown.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct ExitLevels {
    /// Fatal library error during initialization or operation.
    pub critical: u8,
    /// Unexpected loss of the remote carrier.
    pub carrier_lost: u8,
    /// Operator-requested disconnection.
    pub hangup: u8,
    /// Exhausted session time balance.
    pub time_expired: u8,
    /// Inactivity timeout.
    pub inactivity: u8,
    /// Operator request to return control to the host.
    pub return_to_bbs: u8,
    /// Ordinary completion.
    pub normal: u8,
}

/// Process exit behavior and native status codes for automatic shutdown.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub struct ExitPolicy {
    /// None uses the V6 defaults with fatal startup status 1.
    pub levels: Option<ExitLevels>,
    /// Allow V6 to terminate the process on automatic shutdown. Rust
    /// destructors do not run in this case. Explicit cleanup still returns.
    pub terminate_on_automatic_exit: bool,
}

/// Explicit shutdown. The default keeps the connection and supplies code zero.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub struct Shutdown {
    /// Status supplied to the native exit routine.
    pub code: i32,
    /// Request a hangup when closing the session.
    pub hangup: bool,
}

/// When a caller may page the operator.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum PagePolicy {
    /// Reject all pages.
    Never,
    /// Permit pages at any time.
    Always,
    /// Permit pages inside the configured local time window.
    Hours,
}

/// The eight personality displays and the hidden setting.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum StatusLine {
    /// The personality's primary status display.
    Normal,
    /// First alternate display, defined by the personality.
    Alternate1,
    /// Second alternate display, defined by the personality.
    Alternate2,
    /// Third alternate display, defined by the personality.
    Alternate3,
    /// Fourth alternate display, defined by the personality.
    Alternate4,
    /// Fifth alternate display, defined by the personality.
    Alternate5,
    /// Sixth alternate display, defined by the personality.
    Alternate6,
    /// Seventh alternate display, defined by the personality.
    Alternate7,
    /// Hide the operator status line.
    Hidden,
}

/// Operator paging schedule, audible alert and optional status display.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Paging {
    /// Whether to consult the time window when a page arrives.
    pub policy: PagePolicy,
    /// Inclusive local minute after midnight, 0 through 1439.
    pub start_minute: u16,
    /// Exclusive end. Equal times permit all day, earlier ends cross midnight.
    pub end_minute: u16,
    /// Whole seconds, up to 255.
    pub beep: Duration,
    /// None keeps the current status line while paging.
    pub status: Option<StatusLine>,
}

impl Default for Paging {
    fn default() -> Self {
        Self {
            policy: PagePolicy::Hours,
            start_minute: 480,
            end_minute: 1320,
            beep: Duration::from_secs(15),
            status: None,
        }
    }
}

/// Policies that may change during a session. Read the current value before
/// editing it to preserve the effects of the launcher and operator commands.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct SessionPolicy {
    /// When and how callers can page the operator.
    pub page: Paging,
    /// Accept new remote keystrokes. Disabling this discards new caller input.
    pub caller_keyboard: bool,
    /// Suspend idle enforcement without suspending the session time limit.
    pub inactivity_suspended: bool,
    /// Request a screen clear during exit.
    pub clear_on_exit: bool,
    /// Clear even when the caller record requests that the screen be preserved.
    pub always_clear: bool,
    /// Preserve the default RIP text window when clearing.
    pub rip_window: bool,
    /// Send complete color changes.
    pub full_color: bool,
    /// Send unchanged cells too during block updates.
    pub full_updates: bool,
    /// Enable status displays on supporting local interfaces.
    pub status_enabled: bool,
    /// Request additional diagnostics on supported diagnostic builds.
    pub diagnostics: bool,
}
impl Default for SessionPolicy {
    fn default() -> Self {
        Self {
            page: Paging::default(),
            caller_keyboard: true,
            inactivity_suspended: false,
            clear_on_exit: true,
            always_clear: true,
            rip_window: false,
            full_color: false,
            full_updates: false,
            status_enabled: true,
            diagnostics: false,
        }
    }
}
impl SessionPolicy {
    pub(crate) fn validate(self) -> Result<()> {
        if self.page.start_minute >= 1440
            || self.page.end_minute >= 1440
            || self.page.beep.subsec_nanos() != 0
            || self.page.beep.as_secs() > 255
        {
            return Err(Error::InvalidParameter("paging hours or duration"));
        }
        Ok(())
    }
}

impl DoorBuilder {
    /// Set a startup feature switch. Forced-local and silent settings take precedence.
    pub fn enable(mut self, feature: Feature) -> Self {
        self.features.push((feature, true));
        self
    }
    /// Disable a feature before startup. A later enable overrides this setting.
    pub fn disable(mut self, feature: Feature) -> Self {
        self.features.push((feature, false));
        self
    }
    /// Read SYSINFO.DAT or USERINFO.DAT alongside a complete Wildcat-style DOOR.SYS.
    /// Defaults to true for direct and saved startup.
    pub fn wildcat_companions(mut self, enabled: bool) -> Self {
        self.wildcat_companions = Some(enabled);
        self
    }
    /// Let OpenDoors update drop files on exit, including automatic shutdown. Defaults to true.
    pub fn drop_file_writeback(mut self, enabled: bool) -> Self {
        self.drop_file_writeback = Some(enabled);
        self
    }
    /// Clear the RIP screen at startup when RIP is active. Defaults to true.
    pub fn initial_rip_clear(mut self, enabled: bool) -> Self {
        self.initial_rip_clear = Some(enabled);
        self
    }
    /// Classify Unix stdio as local. A DOOR32 type-1 file can supply a raw
    /// stream socket. Telnet and explicit socket overrides are incompatible.
    /// Preserve the caller, node and descriptor ownership. Defaults to false.
    #[cfg(unix)]
    pub fn local_stdio(mut self, enabled: bool) -> Self {
        self.local_stdio = Some(enabled);
        self
    }
    /// Select Unix stream EOF handling independently of local classification.
    #[cfg(unix)]
    pub fn eof_policy(mut self, policy: EofPolicy) -> Self {
        self.disconnect_on_eof = policy == EofPolicy::Disconnect;
        self
    }
    /// Disconnect after Unix stdio EOF and the last buffered input, even
    /// for local sessions or when carrier detection is disabled.
    /// False restores the connection default. Prefer [Self::eof_policy].
    #[cfg(unix)]
    pub fn disconnect_on_eof(self, enabled: bool) -> Self {
        self.eof_policy(if enabled {
            EofPolicy::Disconnect
        } else {
            EofPolicy::ConnectionDefault
        })
    }
    /// Usable entries, excluding the native ring's extra slot. Range 1..=65534.
    pub fn input_capacity(mut self, capacity: u16) -> Self {
        self.capacity = Some(capacity);
        self
    }
    /// Set terminal graphics defaults for a session without launcher capabilities.
    pub fn graphics(mut self, mode: Graphics) -> Self {
        self.graphics = Some(mode);
        self
    }
    /// Apply after native startup so defaults do not overwrite these values.
    pub fn session_policy(mut self, policy: SessionPolicy) -> Self {
        self.policy = Some(policy);
        self
    }
    /// Choose exit codes and automatic shutdown behavior before startup.
    pub fn exit_policy(mut self, policy: ExitPolicy) -> Self {
        self.exit = policy;
        self
    }
    /// Suppress or enable logging before initialization, independently of the path.
    pub fn logging_enabled(mut self, enabled: bool) -> Self {
        self.log_disabled = !enabled;
        self
    }
}
impl Door {
    /// Read this feature's individual switch. Other settings may also affect its use.
    pub fn feature_enabled(&mut self, feature: Feature) -> Result<bool> {
        self.session.feature_enabled(feature)
    }
    /// Change a runtime feature. Startup-only switches cannot be changed here.
    pub fn set_feature_enabled(&mut self, feature: Feature, enabled: bool) -> Result<()> {
        self.session.set_feature_enabled(feature, enabled)
    }
    /// Read the usable input queue capacity in events.
    pub fn input_capacity(&mut self) -> Result<u16> {
        self.session.input_capacity()
    }
    /// Copy the current runtime policies before editing them.
    pub fn session_policy(&mut self) -> Result<SessionPolicy> {
        self.session.session_policy()
    }
    /// Validate and replace the runtime policies as a group.
    pub fn set_session_policy(&mut self, policy: SessionPolicy) -> Result<()> {
        self.session.set_session_policy(policy)
    }
    /// Inspect the current automatic shutdown policy and exit codes.
    pub fn exit_policy(&mut self) -> Result<ExitPolicy> {
        self.session.exit_policy()
    }
    /// Change exit codes and automatic shutdown behavior for this session.
    pub fn set_exit_policy(&mut self, policy: ExitPolicy) -> Result<()> {
        self.session.set_exit_policy(policy)
    }
    /// Start a new allowance from now without changing the BBS balance.
    /// Zero clears the limit. A nonzero warning requests one notification
    /// when at most that much time remains. Both durations must be whole
    /// seconds in the range 0 through [u32::MAX].
    pub fn set_door_time_limit(&mut self, limit: Duration, warning: Duration) -> Result<()> {
        let seconds = |d: Duration| {
            if d.subsec_nanos() != 0 {
                return Err(Error::InvalidParameter("door time limit"));
            }
            u32::try_from(d.as_secs()).map_err(|_| Error::InvalidParameter("door time limit"))
        };
        self.session
            .set_door_time_limit(seconds(limit)?, seconds(warning)?)
    }
    /// Install an absolute session deadline. A deadline in the past or at
    /// zero expires immediately. Use whole seconds for the warning.
    pub fn set_door_deadline(&mut self, deadline: Duration, warning: Duration) -> Result<()> {
        if warning.subsec_nanos() != 0 {
            return Err(Error::InvalidParameter("deadline warning"));
        }
        let warning = u32::try_from(warning.as_secs())
            .map_err(|_| Error::InvalidParameter("deadline warning"))?;
        self.session.set_door_deadline(deadline, warning)
    }
    /// Clear either form of runtime limit.
    pub fn clear_door_deadline(&mut self) -> Result<()> {
        self.session.clear_door_deadline()
    }
    /// Copy literal warning and expiry messages. None restores the default.
    /// Each message must fit in 255 CP437 bytes and contain no NUL.
    pub fn set_door_messages(&mut self, warning: Option<&str>, expiry: Option<&str>) -> Result<()> {
        self.session.set_door_messages(warning, expiry)
    }
    /// Inspect the current balance and deadlines without running the kernel.
    pub fn effective_time(&mut self) -> Result<TimeBudget> {
        self.session.effective_time()
    }
    /// Return the budget and the elapsed session time used to compute it.
    pub fn sample_time(&mut self) -> Result<(TimeBudget, Duration)> {
        self.session.sample_time()
    }
    /// Time withheld by the startup cap. V6 restores this on exit.
    pub fn withheld_time(&mut self) -> Result<Duration> {
        self.session.withheld_time()
    }
    /// Read the transient signed V6 diagnostic code. Prefer operation results.
    pub fn last_diagnostic(&mut self) -> Result<Option<i16>> {
        self.session.last_diagnostic()
    }
    /// Finish with an explicit log status and optional hangup, then return.
    pub fn shutdown(mut self, shutdown: Shutdown) -> Result<()> {
        self.session.shutdown(shutdown)
    }
    /// Finish and terminate with the requested process code, even if cleanup
    /// reports an error. This skips all remaining Rust destructors.
    pub fn exit_process(self, shutdown: Shutdown) -> ! {
        let _ = self.shutdown(shutdown);
        std::process::exit(shutdown.code)
    }
}
