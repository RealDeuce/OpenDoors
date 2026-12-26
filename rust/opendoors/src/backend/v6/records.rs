use super::{sys, text, Session};
use crate::{
    DropFileFormat, DropFileInfo, EncodingErrors, Error, EventStatus, Result, Secret, SystemInfo,
    User, UserId,
};
use std::ffi::{c_char, CStr};

#[derive(Clone, Copy)]
struct Codec {
    utf8: bool,
    errors: EncodingErrors,
}

fn checked<const N: usize>(source: &[u8], name: &'static str) -> Result<[c_char; N]> {
    if source.iter().any(|b| matches!(b, b'\r' | b'\n')) {
        return Err(Error::InvalidParameter(name));
    }
    text::fixed(source, name)
}

impl Codec {
    fn encode<const N: usize>(self, source: &str, name: &'static str) -> Result<[c_char; N]> {
        if self.utf8 {
            checked(source.as_bytes(), name)
        } else {
            checked(&text::encode(source, self.errors)?, name)
        }
    }
    fn lines<const N: usize, const M: usize>(
        self,
        source: [[c_char; N]; M],
    ) -> Result<[String; M]> {
        let mut out = std::array::from_fn(|_| String::new());
        for (dst, src) in out.iter_mut().zip(source) {
            *dst = text::field(&src, self.utf8, self.errors)?;
        }
        Ok(out)
    }
    fn encode_lines<const N: usize, const M: usize>(
        self,
        mut native: [[c_char; N]; M],
        before: &[String; M],
        after: &[String; M],
        name: &'static str,
    ) -> Result<[[c_char; N]; M]> {
        for ((dst, old), new) in native.iter_mut().zip(before).zip(after) {
            if old != new {
                *dst = self.encode(new, name)?;
            }
        }
        Ok(native)
    }
}

fn bytes(src: &[c_char]) -> Vec<u8> {
    src.iter()
        .take_while(|&&b| b != 0)
        .map(|&b| b as u8)
        .collect()
}

fn status(value: u8) -> EventStatus {
    match u32::from(value) {
        sys::ES_DELETED => EventStatus::Deleted,
        sys::ES_ENABLED => EventStatus::Enabled,
        sys::ES_DISABLED => EventStatus::Disabled,
        _ => EventStatus::Other(value),
    }
}

fn encode_status(value: EventStatus) -> u8 {
    match value {
        EventStatus::Deleted => sys::ES_DELETED as u8,
        EventStatus::Enabled => sys::ES_ENABLED as u8,
        EventStatus::Disabled => sys::ES_DISABLED as u8,
        EventStatus::Other(v) => v,
    }
}

impl Session {
    pub(crate) fn launch_info(&mut self) -> Result<crate::LaunchInfo> {
        let mut local = 0;
        let mut keyed = 0;
        let mut id = std::ptr::null();
        let mut number = std::ptr::null();
        // SAFETY: The active session owns the strings. Copy both before another call.
        self.call(|_| unsafe {
            let format = sys::od_get_launch_info_ex(&mut local, &mut id, &mut number, &mut keyed);
            if format < 0 {
                return Err(Error::InvalidParameter("launch info"));
            }
            let field = |p| {
                CStr::from_ptr(p)
                    .to_str()
                    .map(str::to_owned)
                    .map_err(|_| Error::Encoding)
            };
            Ok(crate::LaunchInfo {
                format: drop_format(format as u8),
                local: local != 0,
                source_id: field(id)?,
                source_number: field(number)?,
                has_source_key: keyed != 0,
            })
        })?
    }

    pub(crate) fn drop_file_info(&mut self) -> Result<DropFileInfo> {
        // SAFETY: Copy scalar reports from the active control record.
        self.call(|ptr| unsafe {
            let format = drop_format((*ptr).od_info_type);
            DropFileInfo {
                format,
                extended: (*ptr).od_extended_info != 0,
                remote_access: (*ptr).od_ra_info != 0,
            }
        })
    }
}

fn identity() -> Option<UserId> {
    // SAFETY: Called only within the active session. Copy the transient
    // native key before another call can reuse its buffer.
    unsafe {
        let key = sys::od_get_user_id();
        if key.is_null() {
            return None;
        }
        let original = CStr::from_ptr(key).to_bytes();
        (!original.is_empty()).then(|| UserId(original.to_vec()))
    }
}

macro_rules! read {
    (value, $c:ident, $x:expr) => {
        $x
    };
    (byte, $c:ident, $x:expr) => {
        $x as u8
    };
    (flag, $c:ident, $x:expr) => {
        $x != 0
    };
    (status, $c:ident, $x:expr) => {
        status($x)
    };
    (text, $c:ident, $x:expr) => {
        text::field(&$x, $c.utf8, $c.errors)?
    };
    (lines, $c:ident, $x:expr) => {
        $c.lines($x)?
    };
    (password, $c:ident, $x:expr) => {
        Secret::new(bytes(&$x))
    };
    (crc, $c:ident, $x:expr) => {
        Secret::new($x)
    };
}

macro_rules! prepare {
    (value, $c:ident, $x:expr, $old:expr, $new:expr, $name:expr) => {
        $new
    };
    (byte, $c:ident, $x:expr, $old:expr, $new:expr, $name:expr) => {{
        if matches!($new, b'\r' | b'\n') {
            return Err(Error::InvalidParameter($name));
        }
        $new as c_char
    }};
    (flag, $c:ident, $x:expr, $old:expr, $new:expr, $name:expr) => {
        $new.into()
    };
    (status, $c:ident, $x:expr, $old:expr, $new:expr, $name:expr) => {
        encode_status($new)
    };
    (text, $c:ident, $x:expr, $old:expr, $new:expr, $name:expr) => {
        $c.encode(&$new, $name)?
    };
    (lines, $c:ident, $x:expr, $old:expr, $new:expr, $name:expr) => {
        $c.encode_lines($x, &$old, &$new, $name)?
    };
    (password, $c:ident, $x:expr, $old:expr, $new:expr, $name:expr) => {
        checked($new.expose(), $name)?
    };
    (crc, $c:ident, $x:expr, $old:expr, $new:expr, $name:expr) => {
        *$new.expose()
    };
}

// One field list drives both directions. Each staged Option owns its
// converted native value. No packed-field references or partially applied
// edits survive conversion failures. Untouched bytes stay exactly as read.
macro_rules! record {
    ($ty:ident, $get:ident, $set:ident, $ptr:ident, { $($extra:ident: $expr:expr,)* },
        { $($field:ident: $kind:ident => (*$base:ident).$member:ident,)* }) => {
        impl Session {
            pub(crate) fn $get(&mut self) -> Result<$ty> {
                let errors = self.errors;
                // SAFETY: The live control object is accessed by value.
                // Only byte-aligned character buffers are borrowed.
                self.call(|$ptr| unsafe {
                    let codec = Codec {
                        utf8: matches!(u32::from((*$ptr).od_info_type), sys::BBSDEVDRP | sys::DOORDROPINI),
                        errors,
                    };
                    Ok($ty {
                        $($field: read!($kind, codec, (*$base).$member),)*
                        $($extra: $expr,)*
                    })
                })?
            }

            pub(crate) fn $set(&mut self, before: &$ty, after: &$ty) -> Result<()> {
                let errors = self.errors;
                // SAFETY: All writes are by value during exclusive access
                // to the session. No user code or native callbacks run here.
                self.call(|$ptr| unsafe {
                    let codec = Codec {
                        utf8: matches!(u32::from((*$ptr).od_info_type), sys::BBSDEVDRP | sys::DOORDROPINI),
                        errors,
                    };
                    $(let $field = if before.$field == after.$field { None } else {
                        Some(prepare!($kind, codec, (*$base).$member, before.$field, after.$field, stringify!($field)))
                    };)*
                    $(if let Some(value) = $field { (*$base).$member = value; })*
                    Ok(())
                })?
            }
        }
    };
}

record!(User, user, apply_user, ptr, { id: identity(), name_bytes: bytes(&(*ptr).user_name), }, {
    name: text => (*ptr).user_name,
    location: text => (*ptr).user_location,
    password: password => (*ptr).user_password,
    data_phone: text => (*ptr).user_dataphone,
    home_phone: text => (*ptr).user_homephone,
    last_time: text => (*ptr).user_lasttime,
    last_date: text => (*ptr).user_lastdate,
    attribute: value => (*ptr).user_attribute,
    flags: value => (*ptr).user_flags,
    net_credit: value => (*ptr).user_net_credit,
    account_credit: value => (*ptr).user_account_credit,
    pending: value => (*ptr).user_pending,
    messages: value => (*ptr).user_messages,
    last_read: value => (*ptr).user_lastread,
    security: value => (*ptr).user_security,
    calls: value => (*ptr).user_numcalls,
    uploads: value => (*ptr).user_uploads,
    downloads: value => (*ptr).user_downloads,
    upload_kb: value => (*ptr).user_upk,
    download_kb: value => (*ptr).user_downk,
    today_kb: value => (*ptr).user_todayk,
    minutes_used: value => (*ptr).user_time_used,
    screen_length: value => (*ptr).user_screen_length,
    calls_since_password_change: value => (*ptr).user_last_pwdchange,
    attrib2: value => (*ptr).user_attrib2,
    group: value => (*ptr).user_group,
    netmail_entered: flag => (*ptr).user_netmailentered,
    echomail_entered: flag => (*ptr).user_echomailentered,
    login_time: text => (*ptr).user_logintime,
    login_date: text => (*ptr).user_logindate,
    login_security: value => (*ptr).user_loginsec,
    number: value => (*ptr).user_num,
    read_through: value => (*ptr).user_readthru,
    pages: value => (*ptr).user_numpages,
    download_limit_kb: value => (*ptr).user_downlimit,
    created_at: text => (*ptr).user_timeofcreation,
    login_password: password => (*ptr).user_logonpassword,
    wants_chat: flag => (*ptr).user_wantchat,
    ansi: flag => (*ptr).user_ansi,
    minutes_deducted: value => (*ptr).user_deducted_time,
    menu_stack: lines => (*ptr).user_menustack,
    menu_depth: value => (*ptr).user_menustackpointer,
    alias: text => (*ptr).user_handle,
    comment: text => (*ptr).user_comment,
    first_call: text => (*ptr).user_firstcall,
    combined_record: value => (*ptr).user_combinedrecord,
    birthday: text => (*ptr).user_birthday,
    subscription_expiry_date: text => (*ptr).user_subdate,
    screen_width: value => (*ptr).user_screenwidth,
    language: value => (*ptr).user_language,
    date_format: value => (*ptr).user_date_format,
    forward_to: text => (*ptr).user_forward_to,
    error_free: flag => (*ptr).user_error_free,
    emsi_session: flag => (*ptr).user_emsi_session,
    emsi_terminal: text => (*ptr).user_emsi_crtdef,
    emsi_protocols: text => (*ptr).user_emsi_protocols,
    emsi_capabilities: text => (*ptr).user_emsi_capabilities,
    emsi_requests: text => (*ptr).user_emsi_requests,
    emsi_software: text => (*ptr).user_emsi_software,
    hold_attr1: value => (*ptr).user_hold_attr1,
    hold_attr2: value => (*ptr).user_hold_attr2,
    hold_len: value => (*ptr).user_hold_len,
    chat_reason: text => (*ptr).user_reasonforchat,
    call_sign: text => (*ptr).user_callsign,
    message_area: value => (*ptr).user_msg_area,
    file_area: value => (*ptr).user_file_area,
    protocol: byte => (*ptr).user_protocol,
    file_group: value => (*ptr).user_file_group,
    last_birthday_check: value => (*ptr).user_last_birthday_check,
    sex: byte => (*ptr).user_sex,
    xi_record: value => (*ptr).user_xi_record,
    message_group: value => (*ptr).user_msg_group,
    avatar: flag => (*ptr).user_avatar,
    organization: text => (*ptr).user_org,
    address: lines => (*ptr).user_address,
    password_crc: crc => (*ptr).user_pwd_crc,
    login_password_crc: crc => (*ptr).user_logon_pwd_crc,
    last_cost_menu: text => (*ptr).user_last_cost_menu,
    menu_cost: value => (*ptr).user_menu_cost,
    rip: flag => (*ptr).user_rip,
    rip_version: value => (*ptr).user_rip_ver,
    attrib3: value => (*ptr).user_attrib3,
    expert: flag => (*ptr).user_expert,
});

record!(SystemInfo, system, apply_system, ptr, { node: (*ptr).od_node, }, {
    name: text => (*ptr).system_name,
    sysop: text => (*ptr).sysop_name,
    calls: value => (*ptr).system_calls,
    last_caller: text => (*ptr).system_last_caller,
    start_date: text => (*ptr).timelog_start_date,
    busy_per_hour: value => (*ptr).timelog_busyperhour,
    busy_per_day: value => (*ptr).timelog_busyperday,
    sysop_next: flag => (*ptr).sysop_next,
    last_handle: text => (*ptr).system_last_handle,
    event_status: status => (*ptr).event_status,
    event_start_time: text => (*ptr).event_starttime,
    event_error_level: value => (*ptr).event_errorlevel,
    event_days: value => (*ptr).event_days,
    event_force: flag => (*ptr).event_force,
    event_last_run: text => (*ptr).event_last_run,
});

fn drop_format(value: u8) -> DropFileFormat {
    use DropFileFormat::*;
    match u32::from(value) {
        sys::DORINFO1 => DorInfo,
        sys::EXITINFO => ExitInfo,
        sys::RA1EXITINFO => RemoteAccess1,
        sys::RA2EXITINFO => RemoteAccess2,
        sys::QBBS275EXITINFO => QuickBbs275,
        sys::CHAINTXT => Chain,
        sys::SFDOORSDAT => Spitfire,
        sys::CALLINFO => CallInfo,
        sys::DOORSYS_GAP => Gap,
        sys::DOORSYS_DRWY => DoorWay,
        sys::DOORSYS_WILDCAT => Wildcat,
        sys::TRIBBSSYS => TriBbs,
        sys::DOOR32SYS => Door32,
        sys::BBSDEVDRP => BbsDev,
        sys::DOORDROPINI => DoorDrop,
        sys::CUSTOM => Custom,
        sys::NO_DOOR_FILE => None,
        _ => Other(value),
    }
}

#[derive(Debug)]
pub(crate) struct SavedCaller(pub(super) *const sys::tODCaller);

// SAFETY: Inspection creates a separately allocated immutable record. The
// last Arc frees it and the native release function has no thread affinity.
unsafe impl Send for SavedCaller {}
// SAFETY: Initialization only borrows the contents for reading and the
// one-session claim serializes all changes to the native control record.
unsafe impl Sync for SavedCaller {}

impl Drop for SavedCaller {
    fn drop(&mut self) {
        // SAFETY: The last owner releases the allocation exactly once.
        unsafe { sys::od_free_dropfile(self.0) }
    }
}

impl SavedCaller {
    pub(crate) fn check_companions(config: &crate::DoorBuilder) -> Result<()> {
        if config.wildcat_companions == Some(false) {
            return Ok(());
        }
        let (record, path) = if let Some(r) = &config.record {
            (r.saved.0, r.path.as_path())
        } else if let Some(path) = &config.drop_file {
            (std::ptr::null(), path.as_path())
        } else {
            return Ok(());
        };
        let filename = std::ffi::CString::new(text::path_bytes(path)?)
            .map_err(|_| Error::InvalidParameter("path"))?;
        let mut reason = 0;
        let mut failed = vec![0; filename.as_bytes().len() + 16];
        // SAFETY: The builder owns the record, the input string is terminated,
        // and both output slots are live for this synchronous preflight.
        let code = unsafe {
            sys::od_check_wildcat(
                record,
                filename.as_ptr(),
                config.launcher.drop_file.is_some().into(),
                failed.as_mut_ptr(),
                failed.len(),
                &mut reason,
            )
        };
        if code == 0 {
            return Ok(());
        }
        Err(Self::diagnostic(
            path,
            code,
            reason,
            &failed,
            "Wildcat companion",
        ))
    }

    fn diagnostic(
        path: &std::path::Path,
        code: sys::INT,
        reason: sys::INT,
        failed: &[c_char],
        detail: &'static str,
    ) -> Error {
        use crate::DropIssue;
        let kind = match code as u32 {
            sys::OD_DROP_MISSING => DropIssue::Missing,
            sys::OD_DROP_AMBIGUOUS => DropIssue::Ambiguous,
            sys::OD_DROP_MISMATCH => DropIssue::Mismatch,
            sys::OD_DROP_IO => DropIssue::Io,
            _ => DropIssue::Invalid,
        };
        // SAFETY: Both diagnostic calls use a nonempty zeroed buffer and
        // either leave it empty or copy a complete NUL-terminated path.
        let bytes = unsafe { CStr::from_ptr(failed.as_ptr()) }.to_bytes();
        #[cfg(unix)]
        let selected = {
            use std::os::unix::ffi::OsStrExt;
            std::path::Path::new(std::ffi::OsStr::from_bytes(bytes))
        };
        #[cfg(windows)]
        let selected = std::path::Path::new(std::str::from_utf8(bytes).unwrap_or(""));
        Error::DropFile {
            kind,
            path: if bytes.is_empty() {
                path.to_owned()
            } else {
                selected.to_owned()
            },
            source: (reason != 0).then(|| std::io::Error::from_raw_os_error(reason)),
            detail,
        }
    }

    #[cfg(unix)]
    pub(crate) fn local_stdio_compatible(
        path: Option<&std::path::Path>,
        explicit: bool,
    ) -> Result<bool> {
        let path = path.map(text::path_bytes).transpose()?.unwrap_or_default();
        let filename = std::ffi::CString::new(path).map_err(|_| Error::InvalidParameter("path"))?;
        // SAFETY: The filename stays alive for the synchronous inspection.
        Ok(unsafe { sys::od_local_stdio_compatible(filename.as_ptr(), explicit.into()) != 0 })
    }

    pub(crate) fn transport(&self) -> (crate::DropTransport, Option<usize>, Option<u32>) {
        use crate::DropTransport;
        let mut out = std::mem::MaybeUninit::uninit();
        // SAFETY: The borrowed record remains live and success initializes every field.
        let t = unsafe {
            if sys::od_get_dropfile_transport(self.0, out.as_mut_ptr()) == 0 {
                return (DropTransport::Unknown, None, None);
            }
            out.assume_init()
        };
        let kind = match t.method as u32 {
            sys::OD_TRANSPORT_LOCAL => DropTransport::Local,
            sys::OD_TRANSPORT_STDIO => DropTransport::Stdio,
            sys::OD_TRANSPORT_SERIAL => DropTransport::Serial,
            sys::OD_TRANSPORT_WINSERIAL => DropTransport::WinSerial,
            sys::OD_TRANSPORT_SOCKET => DropTransport::Socket,
            sys::OD_TRANSPORT_TELNET => DropTransport::Telnet,
            sys::OD_TRANSPORT_HANDLE => DropTransport::Handle,
            sys::OD_TRANSPORT_UART => DropTransport::Uart,
            sys::OD_TRANSPORT_FOSSIL => DropTransport::Fossil,
            _ => DropTransport::Unknown,
        };
        (
            kind,
            (t.has_handle != 0).then_some(t.handle),
            (t.has_baud != 0).then_some(t.baud),
        )
    }

    pub(crate) fn source(&self) -> Result<crate::DropSource> {
        let mut source = std::mem::MaybeUninit::uninit();
        // SAFETY: The record stays alive under this borrow. Success fills
        // every slot with a flag or an optional terminated string.
        unsafe {
            if sys::od_get_dropfile_source(self.0, source.as_mut_ptr()) == 0 {
                return Err(Error::InvalidParameter("saved caller"));
            }
            let s = source.assume_init();
            let r = &*self.0;
            let encoding = if r.utf8 != 0 {
                crate::Encoding::Utf8
            } else {
                crate::Encoding::Cp437
            };
            let decode = |p| encoding.decode(CStr::from_ptr(p).to_bytes());
            let text = |p: *const c_char| (!p.is_null()).then(|| decode(p)).transpose();
            let flag = |x: sys::INT| (x >= 0).then_some(x != 0);
            let path = CStr::from_ptr(r.path).to_bytes();
            Ok(crate::DropSource {
                format: drop_format(r.format as u8),
                encoding,
                path: {
                    #[cfg(unix)]
                    {
                        use std::os::unix::ffi::OsStrExt;
                        std::ffi::OsStr::from_bytes(path).into()
                    }
                    #[cfg(windows)]
                    {
                        std::str::from_utf8(path)
                            .map_err(|_| Error::Encoding)?
                            .into()
                    }
                },
                name: decode(r.name)?,
                alias: decode(r.alias)?,
                id: decode(r.id)?,
                number: decode(r.number)?,
                node: decode(r.node)?,
                connection: decode(r.connection)?,
                endpoint: decode(r.endpoint)?,
                minutes: text(s.minutes)?,
                seconds: text(s.seconds)?,
                deadline: text(s.deadline)?,
                baud: text(s.baud)?,
                locked_baud: text(s.locked_baud)?,
                port: text(s.port)?,
                security: text(s.security)?,
                columns: text(s.columns)?,
                rows: text(s.rows)?,
                bbs_name: text(s.bbs_name)?,
                location: text(s.location)?,
                ansi: flag(s.ansi),
                avatar: flag(s.avatar),
                rip: flag(s.rip),
                local_display: flag(s.local_display),
            })
        }
    }

    pub(crate) const ALLOW_BLANK_ACCOUNT: u32 = sys::OD_DROP_ALLOW_BLANK_ACCOUNT;
    pub(crate) const DETECT: u32 = sys::OD_DROP_DETECT;
    pub(crate) const READ: u32 = sys::OD_DROP_READ;
    pub(crate) const SEARCH: u32 = sys::OD_DROP_SEARCH;
    pub(crate) fn inspect(
        path: &std::path::Path,
        formats: &[DropFileFormat],
        mode: u32,
    ) -> Result<crate::DropRecord> {
        let count =
            u16::try_from(formats.len()).map_err(|_| Error::InvalidParameter("format count"))?;
        let formats = formats
            .iter()
            .map(|&format| {
                if format == DropFileFormat::None {
                    return Ok(sys::NO_DOOR_FILE as sys::INT);
                }
                (0..=sys::DOORDROPINI)
                    .find(|&code| drop_format(code as u8) == format)
                    .map(|code| code as sys::INT)
                    .ok_or(Error::InvalidParameter("drop file format"))
            })
            .collect::<Result<Vec<_>>>()?;
        let filename = std::ffi::CString::new(text::path_bytes(path)?)
            .map_err(|_| Error::InvalidParameter("path"))?;
        let mut raw = std::ptr::null();
        // SAFETY: The filename is terminated and the output slot is valid.
        // Errors are static literals. Success owns a record whose terminated
        // fields are copied before the owner can be dropped.
        unsafe {
            let mut code = 0;
            let mut failed = vec![0; filename.as_bytes().len() + 16];
            let mut reason = 0;
            let why = sys::od_inspect_dropfile_detailed(
                filename.as_ptr(),
                mode as sys::INT,
                formats.as_ptr(),
                count,
                &mut raw,
                &mut code,
                failed.as_mut_ptr(),
                failed.len(),
                &mut reason,
            );
            if !why.is_null() {
                return Err(Self::diagnostic(
                    path,
                    code,
                    reason,
                    &failed,
                    CStr::from_ptr(why).to_str().unwrap_or("drop file"),
                ));
            }
            let saved = std::sync::Arc::new(Self(raw));
            let record = &*raw;
            let encoding = if record.utf8 != 0 {
                crate::Encoding::Utf8
            } else {
                crate::Encoding::Cp437
            };
            let read = |p| CStr::from_ptr(p).to_bytes().to_vec();
            let token = |p| String::from_utf8(read(p)).map_err(|_| Error::Encoding);
            let name_bytes = read(record.name);
            let alias_bytes = read(record.alias);
            Ok(crate::DropRecord {
                fields: crate::DropFields {
                    format: drop_format(record.format as u8),
                    encoding,
                    path: {
                        #[cfg(unix)]
                        {
                            use std::os::unix::ffi::OsStringExt;
                            std::ffi::OsString::from_vec(read(record.path)).into()
                        }
                        #[cfg(windows)]
                        {
                            token(record.path)?.into()
                        }
                    },
                    name: encoding.decode(&name_bytes)?,
                    alias: encoding.decode(&alias_bytes)?,
                    name_bytes,
                    alias_bytes,
                    id: token(record.id)?,
                    number: token(record.number)?,
                    node: token(record.node)?,
                    connection: token(record.connection)?,
                    endpoint: encoding.decode(&read(record.endpoint))?,
                },
                saved,
            })
        }
    }
}
