use crate::{Door, Result};
use std::time::Duration;

/// Persistent caller key supplied or synthesized by the BBS. The bytes
/// can contain legacy text, so equality and hashing preserve them exactly.
#[derive(Clone, Debug, Eq, PartialEq, Hash)]
pub struct UserId(pub(crate) Vec<u8>);

impl UserId {
    /// Borrow the exact identifier bytes for storage or comparison.
    pub fn as_bytes(&self) -> &[u8] {
        &self.0
    }
}

/// Data intentionally excluded from diagnostic formatting. Copies remain
/// in memory until released. No encryption or memory wiping is implied.
#[derive(Clone, Eq, PartialEq)]
pub struct Secret<T>(T);

impl<T> Secret<T> {
    /// Wrap password bytes or a stored checksum for a caller edit.
    pub fn new(value: T) -> Self {
        Self(value)
    }

    /// Borrow the sensitive value. Keep it out of logs and terminal output.
    pub fn expose(&self) -> &T {
        &self.0
    }
}

impl<T> std::fmt::Debug for Secret<T> {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str("[redacted]")
    }
}

/// BBS event state. Preserve unknown values on round trips.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum EventStatus {
    /// The BBS marked this event as deleted.
    Deleted,
    /// The event is scheduled to run.
    Enabled,
    /// The event is defined but inactive.
    Disabled,
    /// An unrecognized status byte retained from the record.
    Other(u8),
}

/// Effective source of the session record.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub enum DropFileFormat {
    /// DORINFO definition file, including node-specific names.
    DorInfo,
    /// Standard EXITINFO.BBS extended record.
    ExitInfo,
    /// RemoteAccess 1.x EXITINFO.BBS layout.
    RemoteAccess1,
    /// RemoteAccess 2.x EXITINFO.BBS layout.
    RemoteAccess2,
    /// QuickBBS 2.75 EXITINFO.BBS layout.
    QuickBbs275,
    /// CHAIN.TXT caller record.
    Chain,
    /// Spitfire SFDOORS.DAT record.
    Spitfire,
    /// CALLINFO.BBS caller record.
    CallInfo,
    /// GAP layout of DOOR.SYS.
    Gap,
    /// DoorWay layout of DOOR.SYS.
    DoorWay,
    /// Wildcat layout of DOOR.SYS.
    Wildcat,
    /// TRIBBS.SYS caller record.
    TriBbs,
    /// DOOR32.SYS, which can supply an existing connection.
    Door32,
    /// BBSDev launcher record.
    BbsDev,
    /// DOORDROP.INI launcher record.
    DoorDrop,
    /// Fields supplied by a custom reader or configuration mapping.
    Custom,
    /// No native door information file was selected.
    None,
    /// Unrecognized native format code, preserved for inspection.
    Other(u8),
}

/// Reason that inspecting a caller file failed.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[non_exhaustive]
pub enum DropIssue {
    /// No matching file.
    Missing,
    /// More than one candidate in the selected format.
    Ambiguous,
    /// Detected layout conflicts with the expected format.
    Mismatch,
    /// Invalid fields or inspection parameters.
    Invalid,
    /// Cannot open or read the selected file.
    Io,
}

/// Snapshot copied from the saved caller. Optional fields distinguish
/// absence from an explicit zero or empty string.
#[derive(Clone, Debug)]
pub struct DropSource {
    /// Detected source format.
    pub format: DropFileFormat,
    /// Original file encoding.
    pub encoding: Encoding,
    /// Selected filename.
    pub path: std::path::PathBuf,
    /// Original caller name.
    pub name: String,
    /// Original alias.
    pub alias: String,
    /// Opaque account ID.
    pub id: String,
    /// Account number.
    pub number: String,
    /// Node number.
    pub node: String,
    /// Connection method.
    pub connection: String,
    /// Original endpoint.
    pub endpoint: String,
    /// Minutes left.
    pub minutes: Option<String>,
    /// Seconds left.
    pub seconds: Option<String>,
    /// Absolute deadline text.
    pub deadline: Option<String>,
    /// Reported connection rate.
    pub baud: Option<String>,
    /// Locked rate or lock indicator.
    pub locked_baud: Option<String>,
    /// Port token.
    pub port: Option<String>,
    /// Access level or role.
    pub security: Option<String>,
    /// Terminal columns.
    pub columns: Option<String>,
    /// Screen length.
    pub rows: Option<String>,
    /// BBS name.
    pub bbs_name: Option<String>,
    /// Caller location.
    pub location: Option<String>,
    /// ANSI capability.
    pub ansi: Option<bool>,
    /// AVATAR capability.
    pub avatar: Option<bool>,
    /// RIP capability.
    pub rip: Option<bool>,
    /// Permission for local display.
    pub local_display: Option<bool>,
}

/// Original fields captured before name normalization or session overrides.
/// The immutable fields and the native record are captured together.
#[derive(Clone, Debug)]
pub struct DropRecord {
    pub(crate) fields: DropFields,
    pub(crate) saved: std::sync::Arc<crate::backend::SavedCaller>,
}

impl std::ops::Deref for DropRecord {
    type Target = DropFields;
    fn deref(&self) -> &DropFields {
        &self.fields
    }
}

/// Read-only fields of an inspected [DropRecord].
#[derive(Clone, Debug)]
#[non_exhaustive]
pub struct DropFields {
    /// Source format, suitable for namespacing account identifiers.
    pub format: DropFileFormat,
    /// File text encoding, independent of the terminal.
    pub encoding: Encoding,
    /// Path of the selected file.
    pub path: std::path::PathBuf,
    /// Original name decoded without case conversion.
    pub name: String,
    /// Original alias or an empty string.
    pub alias: String,
    /// Exact name bytes.
    pub name_bytes: Vec<u8>,
    /// Exact alias bytes.
    pub alias_bytes: Vec<u8>,
    /// Opaque source ID, empty when absent.
    pub id: String,
    /// Original account number as written, empty when absent.
    pub number: String,
    /// Source node as written.
    pub node: String,
    /// Transport specified in the file.
    pub connection: String,
    /// Unadopted endpoint text.
    pub endpoint: String,
}

/// Active classification and original account fields, independent of User.id.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct LaunchInfo {
    /// Detected drop file.
    pub format: DropFileFormat,
    /// Effective local caller classification.
    pub local: bool,
    /// Launcher key or original account number, empty if absent.
    pub source_id: String,
    /// Original account spelling, empty if absent.
    pub source_number: String,
    /// True for an explicit launcher key, including one equal to the number.
    pub has_source_key: bool,
}

/// Declared method of an inspected caller before overrides.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[non_exhaustive]
pub enum DropTransport {
    /// No recognized token.
    Unknown,
    /// Local session.
    Local,
    /// Standard streams.
    Stdio,
    /// Serial descriptor or port.
    Serial,
    /// Windows serial handle.
    WinSerial,
    /// Raw socket.
    Socket,
    /// Socket requiring Telnet.
    Telnet,
    /// Inherited handle.
    Handle,
    /// UART.
    Uart,
    /// FOSSIL driver.
    Fossil,
}

impl DropRecord {
    /// Classify the original connection without probing it.
    pub fn transport(&self) -> DropTransport {
        self.saved.transport().0
    }
    /// A numeric inherited endpoint. Excludes port numbers and local placeholders.
    pub fn handle(&self) -> Option<usize> {
        self.saved.transport().1
    }
    /// Connection rate, distinguishing missing or nonnumeric text from zero.
    pub fn baud_rate(&self) -> Option<u32> {
        self.saved.transport().2
    }

    /// Read the saved source fields independently of edits to public copies.
    pub fn source(&self) -> Result<DropSource> {
        self.saved.source()
    }

    /// Validate a file independently of initialization. An expected format
    /// restricts the accepted source. Pass None to accept any supported type.
    pub fn inspect(
        path: impl AsRef<std::path::Path>,
        expected: Option<DropFileFormat>,
    ) -> Result<Self> {
        Self::detect(path, expected)
    }

    /// Detect by filename with an optional filter and structured failures.
    pub fn detect(
        path: impl AsRef<std::path::Path>,
        expected: Option<DropFileFormat>,
    ) -> Result<Self> {
        DropOptions::default().detect(path, expected)
    }

    /// Read an explicit format from an arbitrary filename.
    pub fn read(path: impl AsRef<std::path::Path>, format: DropFileFormat) -> Result<Self> {
        DropOptions::default().read(path, format)
    }

    /// Select a unique record in the first matching format.
    pub fn find(directory: impl AsRef<std::path::Path>, order: &[DropFileFormat]) -> Result<Self> {
        DropOptions::default().find(directory, order)
    }
}

/// Options for inspecting caller files. Defaults require a DOOR32 account.
#[derive(Clone, Copy, Debug, Default)]
pub struct DropOptions {
    flags: u32,
}

impl DropOptions {
    /// Accept an empty DOOR32 account without treating it as account zero.
    pub fn allow_blank_account(mut self, allow: bool) -> Self {
        if allow {
            self.flags |= crate::backend::SavedCaller::ALLOW_BLANK_ACCOUNT;
        } else {
            self.flags &= !crate::backend::SavedCaller::ALLOW_BLANK_ACCOUNT;
        }
        self
    }

    /// Detect by filename with an optional filter and structured failures.
    pub fn detect(
        self,
        path: impl AsRef<std::path::Path>,
        expected: Option<DropFileFormat>,
    ) -> Result<DropRecord> {
        crate::backend::SavedCaller::inspect(
            path.as_ref(),
            &[expected.unwrap_or(DropFileFormat::None)],
            crate::backend::SavedCaller::DETECT | self.flags,
        )
    }

    /// Read an explicit format from an arbitrary filename.
    pub fn read(
        self,
        path: impl AsRef<std::path::Path>,
        format: DropFileFormat,
    ) -> Result<DropRecord> {
        crate::backend::SavedCaller::inspect(
            path.as_ref(),
            &[format],
            crate::backend::SavedCaller::READ | self.flags,
        )
    }

    /// Select a unique record in the first matching format.
    pub fn find(
        self,
        directory: impl AsRef<std::path::Path>,
        order: &[DropFileFormat],
    ) -> Result<DropRecord> {
        crate::backend::SavedCaller::inspect(
            directory.as_ref(),
            order,
            crate::backend::SavedCaller::SEARCH | self.flags,
        )
    }
}

/// Observed drop-file properties. The library selects writeback from these
/// values, so a live session cannot change them.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct DropFileInfo {
    /// Format selected by the native reader.
    pub format: DropFileFormat,
    /// The BBS provided an EXITINFO.BBS record.
    pub extended: bool,
    /// The extended record uses the RemoteAccess 1.x or 2.x layout.
    pub remote_access: bool,
}

/// An owned snapshot. It remains valid across later calls and after shutdown.
#[derive(Clone, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct User {
    /// Stable caller key when the host or library can identify the caller.
    pub id: Option<UserId>,
    pub(crate) name_bytes: Vec<u8>,
    /// Current caller’s name.
    pub name: String,
    /// Caller’s city or other location text.
    pub location: String,
    /// Password bytes from the caller record. An empty field can also mean unavailable.
    /// Use [Secret::expose] only where needed. Keep decoded text out of logs.
    pub password: Secret<Vec<u8>>,
    /// Data or business telephone number.
    pub data_phone: String,
    /// Home telephone number from the caller record.
    pub home_phone: String,
    /// Time of the previous call, normally HH:MM.
    pub last_time: String,
    /// Date of the previous call in the host’s format.
    pub last_date: String,
    /// First EXITINFO attribute mask, including the screen-clearing preference.
    pub attribute: u8,
    /// Four bytes of BBS-defined access flags.
    pub flags: [u8; 4],
    /// Remaining NetMail credit.
    pub net_credit: u32,
    /// Separate 32-bit session credit in pre-RA2 EXITINFO records.
    pub account_credit: u32,
    /// Value of NetMail written by this caller and pending processing.
    pub pending: u32,
    /// Total messages written by the caller.
    pub messages: u16,
    /// Highest message number read.
    pub last_read: u32,
    /// Current numeric BBS access level.
    pub security: u16,
    /// Number of calls made by this user.
    pub calls: u32,
    /// Files uploaded by the caller.
    pub uploads: u32,
    /// Files downloaded by the caller.
    pub downloads: u32,
    /// Total uploaded kilobytes.
    pub upload_kb: u32,
    /// Total downloaded kilobytes.
    pub download_kb: u32,
    /// Kilobytes downloaded today.
    pub today_kb: u32,
    /// Elapsed BBS session minutes reported by EXITINFO.
    pub minutes_used: u16,
    /// Reported terminal rows.
    pub screen_length: u16,
    /// Calls since the last password change.
    pub calls_since_password_change: u8,
    /// Second EXITINFO caller attribute mask.
    pub attrib2: u8,
    /// Caller’s RemoteAccess group number.
    pub group: u16,
    /// True when new NetMail has been entered.
    pub netmail_entered: bool,
    /// True when new EchoMail has been entered.
    pub echomail_entered: bool,
    /// Time of the current BBS login, normally HH:MM.
    pub login_time: String,
    /// Date of the current BBS login.
    pub login_date: String,
    /// Security level at login from EXITINFO.BBS.
    pub login_security: i32,
    /// BBS user database record number. Numbering depends on the host.
    pub number: u16,
    /// Raw signed EXITINFO read-through value.
    pub read_through: i16,
    /// Number of requests to page the operator.
    pub pages: i16,
    /// Download allowance for this call in kilobytes.
    pub download_limit_kb: i16,
    /// Creation time recorded by EXITINFO.
    pub created_at: String,
    /// Password captured at login. Keep private.
    pub login_password: Secret<Vec<u8>>,
    /// True when the caller has requested chat.
    pub wants_chat: bool,
    /// True permits ANSI terminal commands.
    pub ansi: bool,
    /// Time deducted during this call in extended RemoteAccess records.
    pub minutes_deducted: i16,
    /// BBS menu history with up to 50 menu names.
    pub menu_stack: [String; 50],
    /// BBS menu stack position. QuickBBS allows 0 through 20, other layouts through 50.
    pub menu_depth: u8,
    /// Caller’s handle when available.
    pub alias: String,
    /// Operator’s private note about this caller.
    pub comment: String,
    /// First call date from the host.
    pub first_call: String,
    /// Bitmap of combined message areas, starting with the low bit of byte zero.
    pub combined_record: [u8; 200],
    /// Birth date used by supported status displays.
    pub birthday: String,
    /// Subscription expiration date in the host’s date format.
    pub subscription_expiry_date: String,
    /// Reported terminal columns.
    pub screen_width: u16,
    /// RemoteAccess language table index.
    pub language: u8,
    /// RemoteAccess date display selector.
    pub date_format: u8,
    /// RemoteAccess message forwarding destination.
    pub forward_to: String,
    /// True denotes a connection reported as error-corrected.
    pub error_free: bool,
    /// IEMSI session flag from RemoteAccess.
    pub emsi_session: bool,
    /// IEMSI terminal definition.
    pub emsi_terminal: String,
    /// Transfer protocols reported by the IEMSI client.
    pub emsi_protocols: String,
    /// Client capability list from the IEMSI handshake.
    pub emsi_capabilities: String,
    /// Client requests from the IEMSI handshake.
    pub emsi_requests: String,
    /// IEMSI client software identification.
    pub emsi_software: String,
    /// First held-message attribute byte.
    pub hold_attr1: u8,
    /// Second held-message attribute byte.
    pub hold_attr2: u8,
    /// Raw held-message length byte.
    pub hold_len: u8,
    /// Reason given for requesting an operator chat.
    pub chat_reason: String,
    /// Caller’s amateur radio call sign.
    pub call_sign: String,
    /// Current message area number.
    pub message_area: u16,
    /// Current file area number.
    pub file_area: u16,
    /// RemoteAccess default transfer protocol selector.
    pub protocol: u8,
    /// Current file group number.
    pub file_group: u16,
    /// RemoteAccess last date-of-birth check byte.
    pub last_birthday_check: u8,
    /// Single-byte value supplied by the BBS.
    pub sex: u8,
    /// Record number in USERXI.BBS.
    pub xi_record: u32,
    /// Current message group number.
    pub message_group: u16,
    /// True permits AVATAR terminal commands.
    pub avatar: bool,
    /// Organization from the extended caller record.
    pub organization: String,
    /// Up to three postal address lines.
    pub address: [String; 3],
    /// Stored RemoteAccess password checksum. Keep private.
    pub password_crc: Secret<i32>,
    /// Password checksum at login. Keep private.
    pub login_password_crc: Secret<i32>,
    /// Base name of the last chargeable menu.
    pub last_cost_menu: String,
    /// Cost per minute associated with `last_cost_menu`.
    pub menu_cost: u16,
    /// True when RIP graphics are active.
    pub rip: bool,
    /// Raw RIP version byte supplied by RemoteAccess.
    pub rip_version: u8,
    /// Third RemoteAccess caller attribute mask.
    pub attrib3: u8,
    /// Expert mode preference from TRIBBS.SYS.
    pub expert: bool,
}

/// Owned BBS and event information. Available details depend on the drop file.
#[derive(Clone, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct SystemInfo {
    /// BBS name supplied by the host.
    pub name: String,
    /// Name of the system operator.
    pub sysop: String,
    /// System-wide call count from EXITINFO.
    pub calls: i32,
    /// Previous caller’s name.
    pub last_caller: String,
    /// Starting date of the BBS traffic log.
    pub start_date: String,
    /// Hourly traffic counters indexed by hour 0 through 23.
    pub busy_per_hour: [i16; 24],
    /// Daily traffic counters indexed from Sunday through Saturday.
    pub busy_per_day: [i16; 7],
    /// True requests that the BBS reserve the next session for the sysop.
    pub sysop_next: bool,
    /// Previous caller’s alias in RemoteAccess 2.x.
    pub last_handle: String,
    /// State of the next BBS event.
    pub event_status: EventStatus,
    /// Scheduled event time, normally HH:MM.
    pub event_start_time: String,
    /// BBS error level associated with this event.
    pub event_error_level: u8,
    /// Sunday through Saturday in bits 0–6. Bit 7 means every day.
    pub event_days: u8,
    /// True for a forced event.
    pub event_force: bool,
    /// Date when the BBS event last ran.
    pub event_last_run: String,
    /// Effective node number after startup processing.
    pub node: u16,
}

/// Encoding used on the remote connection. V6 screen cells use CP437.
/// Allow for additional encodings when matching the connection type.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub enum Encoding {
    /// IBM PC code page 437, one byte per character.
    Cp437,
    /// UTF-8 text on the connection, with CP437 cells in the native screen.
    Utf8,
}

/// Policy for text that cannot be represented by the selected codec.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub enum EncodingErrors {
    /// Return [crate::Error::Encoding] on a failed conversion.
    #[default]
    Strict,
    /// Use '?' for outgoing CP437 and U+FFFD for malformed UTF-8 input.
    Replace,
}

/// Origin of one terminal dimension.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum SizeSource {
    /// A conventional fallback.
    Assumed,
    /// Supplied by the application, launcher or caller record.
    Supplied,
    /// Measured from the local terminal.
    Detected,
}

/// Effective terminal size and configured pagination.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct Geometry {
    /// Estimated terminal width in cells.
    pub columns: u16,
    /// Estimated terminal height in cells.
    pub rows: u16,
    /// Active line count used for pagination.
    pub page_length: u16,
    /// Origin of the width.
    pub column_source: SizeSource,
    /// Origin of the height.
    pub row_source: SizeSource,
    /// Origin of the page length.
    pub page_source: SizeSource,
}

impl Geometry {
    /// Test a positive rectangle against terminal size, independent of page length.
    pub fn fits(&self, columns: u16, rows: u16) -> bool {
        columns > 0 && rows > 0 && columns <= self.columns && rows <= self.rows
    }
}

/// BBS-reported terminal capabilities. A local window can be smaller.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct Terminal {
    /// Reported width of the text display in cells.
    pub columns: u16,
    /// Reported screen length in text rows.
    pub rows: u16,
    /// The terminal supports ANSI escape sequences.
    pub ansi: bool,
    /// The terminal supports AVATAR commands.
    pub avatar: bool,
    /// The terminal supports Remote Imaging Protocol graphics.
    pub rip: bool,
    /// RIP version byte supplied by RemoteAccess. Zero when unavailable.
    pub rip_version: u8,
    /// Whether the path supports eight-bit characters.
    pub eight_bit: bool,
    /// Current connection codec for text input and output.
    pub encoding: Encoding,
}

/// Caller time balance as represented by the native minute counter.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub enum TimeRemaining {
    /// Session time with whole-minute precision. Expired balances are zero.
    Finite(Duration),
    /// The V6 counter is saturated. The BBS may have no deadline or a distant one.
    AtMaximum,
}

/// Whole-second inactivity limit and advance warning. A zero warning is silent.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Inactivity {
    /// Idle interval before disconnection. Zero disables enforcement.
    pub timeout: Duration,
    /// Lead time before timeout. Zero suppresses the warning.
    pub warning: Duration,
}

impl Inactivity {
    /// Turn off both enforcement and advance warnings.
    pub const DISABLED: Self = Self::new(Duration::ZERO, Duration::ZERO);

    /// The warning must fit inside the timeout. Validation occurs when applied.
    pub const fn new(timeout: Duration, warning: Duration) -> Self {
        Self { timeout, warning }
    }
}

/// Effective line configuration. A port number alone does not imply
/// serial I/O. Use [Door::connection] to distinguish local sessions.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
#[non_exhaustive]
pub struct LineSettings {
    /// Zero-based port, or None for a negative local marker.
    pub port: Option<u16>,
    /// Line rate. Zero means local, one can indicate stdio or a socket.
    pub baud: u32,
    /// Reported peer rate or the line rate as a fallback.
    pub connect_speed: u32,
    /// Whether the kernel acts on loss of carrier.
    pub carrier_detection: bool,
}

impl Door {
    /// Read the current operator display status. Always false on Windows
    /// and when the Unix operator display is unavailable or disabled.
    pub fn local_display_is_tty(&mut self) -> Result<bool> {
        self.session.local_display_is_tty()
    }

    /// Select eight-bit or seven-bit character framing without changing
    /// encoding, Telnet BINARY or the serial driver.
    pub fn set_eight_bit(&mut self, enabled: bool) -> Result<()> {
        self.session.set_eight_bit(enabled)
    }

    /// Allow or suppress ANSI commands for the current caller.
    pub fn set_ansi(&mut self, enabled: bool) -> Result<()> {
        self.session.set_ansi(enabled)
    }

    /// Allow or suppress AVATAR commands for the current caller.
    pub fn set_avatar(&mut self, enabled: bool) -> Result<()> {
        self.session.set_avatar(enabled)
    }

    /// Change the active RIP graphics flag, preserving the version byte.
    pub fn set_rip(&mut self, enabled: bool) -> Result<()> {
        self.session.set_rip(enabled)
    }

    /// Probe for missing ANSI and RIP capabilities. Each remote probe can
    /// discard type-ahead and wait 660 ms. A local zero-rate session enables
    /// ANSI immediately. AVATAR cannot be detected this way.
    pub fn autodetect(&mut self) -> Result<Terminal> {
        self.session.autodetect()
    }

    /// Sample line rates, port and carrier-loss handling.
    pub fn line_settings(&mut self) -> Result<LineSettings> {
        self.session.line_settings()
    }

    /// Control automatic shutdown on carrier loss. Manual carrier queries
    /// remain available through [Self::connection].
    pub fn set_carrier_detection(&mut self, enabled: bool) -> Result<()> {
        self.session.set_carrier_detection(enabled)
    }

    /// Raise or lower Data Terminal Ready. Lowering can disconnect a modem
    /// and closes a socket. Raising DTR cannot reopen a socket. Disable
    /// automatic carrier detection first if processing must continue.
    pub fn set_dtr(&mut self, high: bool) -> Result<()> {
        self.session.set_dtr(high)
    }

    /// Read original account fields and active classification without a settings snapshot.
    pub fn launch_info(&mut self) -> Result<LaunchInfo> {
        self.session.launch_info()
    }

    /// Read the format and extension flags selected during startup.
    pub fn drop_file_info(&mut self) -> Result<DropFileInfo> {
        self.session.drop_file_info()
    }

    /// Edit a fresh snapshot and commit the changed fields together. A panic
    /// or failed conversion leaves the live record alone. Identity keys are
    /// derived by the BBS. Re-read the user after changing a name or number.
    pub fn edit_user(&mut self, edit: impl FnOnce(&mut User)) -> Result<()> {
        let before = self.user()?;
        let mut after = before.clone();
        edit(&mut after);
        if before.id != after.id || before.name_bytes != after.name_bytes {
            return Err(crate::Error::InvalidParameter("derived user identity"));
        }
        if before.menu_depth != after.menu_depth {
            let limit = if self.drop_file_info()?.format == DropFileFormat::QuickBbs275 {
                20
            } else {
                50
            };
            if after.menu_depth > limit {
                return Err(crate::Error::InvalidParameter("menu depth"));
            }
        }
        self.session.apply_user(&before, &after)
    }

    /// Update BBS details, traffic or event information together. Node
    /// selection belongs to startup and cannot change during a session.
    pub fn edit_system(&mut self, edit: impl FnOnce(&mut SystemInfo)) -> Result<()> {
        let before = self.system()?;
        let mut after = before.clone();
        edit(&mut after);
        if after.node != before.node {
            return Err(crate::Error::InvalidParameter("live node"));
        }
        self.session.apply_system(&before, &after)
    }

    /// Copy the caller record. Use [Door::edit_user] to apply changes.
    pub fn user(&mut self) -> Result<User> {
        self.session.user()
    }
    /// Copy the BBS, node and scheduled event information.
    pub fn system(&mut self) -> Result<SystemInfo> {
        self.session.system()
    }
    /// Physical local columns and rows, when measurable.
    pub fn physical_size(&mut self) -> Result<Option<(u16, u16)>> {
        self.session.physical_size()
    }
    /// Local and remote display generations. Compare for inequality after painting.
    pub fn screen_generation(&mut self) -> Result<(u32, u32)> {
        self.session.screen_generation()
    }
    /// Estimate terminal dimensions separately from pagination.
    pub fn geometry(&mut self) -> Result<Geometry> {
        self.session.geometry()
    }
    /// Inspect the effective screen dimensions, graphics capabilities and encoding.
    pub fn terminal(&mut self) -> Result<Terminal> {
        self.session.terminal()
    }
    /// Read the caller's remaining session time in whole minutes.
    pub fn time_remaining(&mut self) -> Result<TimeRemaining> {
        self.session.time_remaining()
    }

    /// Replace the active balance in whole minutes. V6 can add back minutes
    /// withheld at startup and write the adjusted balance to legacy records.
    pub fn set_time_remaining(&mut self, remaining: Duration) -> Result<()> {
        self.session.set_time_remaining(remaining)
    }
    /// Read the inactivity timeout and its warning interval.
    pub fn inactivity(&mut self) -> Result<Inactivity> {
        self.session.inactivity()
    }
    /// Replace both inactivity timers. Supply whole seconds and a warning within the timeout.
    pub fn set_inactivity(&mut self, policy: Inactivity) -> Result<()> {
        self.session.set_inactivity(policy)
    }
}

impl Terminal {
    /// Whether a positive rectangle fits the configured viewport.
    pub fn fits(&self, columns: u16, rows: u16) -> bool {
        columns > 0 && rows > 0 && columns <= self.columns && rows <= self.rows
    }
    /// Remove controls, unmappable characters and outer spaces and fit CP437 cells.
    pub fn fit_text(text: &str, cells: usize) -> String {
        Self::fit_text_with(text, cells, None)
    }

    /// Compose CP437 accents and replace unmappable characters with a CP437 byte.
    /// None or zero omits them. The output still excludes controls.
    pub fn fit_text_with(text: &str, cells: usize, replacement: Option<u8>) -> String {
        crate::backend::fit_text(text.as_bytes().to_vec(), cells, replacement.unwrap_or(0))
    }
}
impl User {
    /// The caller's nonempty alias or their name.
    pub fn display_name(&self) -> &str {
        if self.alias.is_empty() {
            &self.name
        } else {
            &self.alias
        }
    }

    /// Current encoded name, including normalization and profile changes.
    /// Use DropRecord for original spelling and Door::launch_info for source identity.
    pub fn name_bytes(&self) -> &[u8] {
        &self.name_bytes
    }
}
impl Encoding {
    /// Strictly encode a data record without adding terminators or framing.
    pub fn encode(self, text: &str) -> Result<Vec<u8>> {
        match self {
            Self::Cp437 => crate::backend::encode(text, EncodingErrors::Strict),
            Self::Utf8 => Ok(text.as_bytes().to_vec()),
        }
    }
    /// Replace unmappable CP437 characters with the supplied byte, or skip
    /// them with None. UTF-8 always retains the original text.
    pub fn encode_with(self, text: &str, replacement: Option<u8>) -> Vec<u8> {
        match self {
            Self::Cp437 => text
                .chars()
                .filter_map(|ch| crate::backend::cp437_byte(ch).or(replacement))
                .collect(),
            Self::Utf8 => text.as_bytes().to_vec(),
        }
    }

    /// Decode a complete data record, preserving embedded control characters.
    pub fn decode(self, bytes: &[u8]) -> Result<String> {
        match self {
            Self::Cp437 => Ok(bytes
                .iter()
                .copied()
                .map(crate::backend::character)
                .collect()),
            Self::Utf8 => std::str::from_utf8(bytes)
                .map(str::to_owned)
                .map_err(|_| crate::Error::Encoding),
        }
    }
}
