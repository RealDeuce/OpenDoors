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
    pub(crate) fn drop_file_info(&mut self) -> Result<DropFileInfo> {
        use DropFileFormat::*;
        // SAFETY: Copy scalar reports from the active control record.
        self.call(|ptr| unsafe {
            let value = (*ptr).od_info_type;
            let format = match u32::from(value) {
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
            };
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
