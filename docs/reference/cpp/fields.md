# C++20 field catalogue

The 237 value tags below belong to `opendoors::fields`. Pass the tag itself to
[`get`](door-get.md) for an owned value. The last column links to the
native field's meaning, source and availability. A drop file may supply
only a subset of the caller record. The [callback and component table](#callbacks-and-components)
covers the other 19 native members.

For example, `user_loginsec` is **the security level at login**. Only
`EXITINFO.BBS` supplies it. Compare it with the current `user_security`
to detect a change during the call. For the time of day use `user_logintime`.

## Example

With an active `opendoors::door& d` and an `EXITINFO.BBS` record, compare
the two levels before deciding whether to reload the caller's permissions.

```cpp
using namespace opendoors;
auto at_login = d.get(fields::user_loginsec);
auto current = d.get(fields::user_security);
if (at_login != current)
    d.println("Security level changed during this call.");
```

## When to write a field

All tags support reads. The write column gives the permitted setters.
The compiler rejects a setter outside its permitted phases.

| Write | [Builder](door_builder-set.md) | [Missing file](startup_fields-set.md) | [Active door](door-set.md) | [Before exit](exit_fields-set.md) |
| --- | --- | --- | --- | --- |
| both | Before initialization | Yes | Yes | Yes |
| startup | Before initialization | Yes | No | No |
| live | After initialization | No | Yes | No |
| read only | No | No | No | No |

The builder combines `inactivity` and `inactive_warning` into one
[timeout policy](door_builder-inactivity.md) and applies it after initialization.
Use [`set_inactivity`](door-set_inactivity.md) to change a running timer.

## Value types and limits

Text is UTF-8 in C++. Limits count **encoded bytes per string**, excluding
the terminating NUL. Fixed text uses CP437 except for `user_name`, `user_handle`,
`user_location`, `system_name` and `sysop_name` in an active BBSDEV record,
which use UTF-8. An empty limit indicates no fixed text buffer or a non-text
value. Use the exact array length shown, including for arrays of prompts.
`box_chars` holds eight raw glyph bytes. Scalar types follow the declarations
in `OpenDoor.h`. For enum fields, supply the named type from `opendoors`.

| Type | Enumerators |
| --- | --- |
| `communication` | `automatic`, `fossil`, `internal`, `windows`, `door32`, `socket`, `stdio` |
| `flow_control` | `automatic`, `rts_cts`, `none` |
| `event_state` | `deleted`, `enabled`, `disabled` |
| `paging` | `disabled`, `enabled`, `hours` |
| `drop_format` | `dorinfo`, `exitinfo`, `ra1`, `chain`, `sfdoors`, `callinfo`, `gap`, `doorway`, `quickbbs`, `custom`, `wildcat`, `ra2`, `tribbs`, `door32`, `bbsdev`, `none` |
| `feature` | `info_file`, `carrier_detection`, `timeout`, `local_override`, `baud_setting`, `local_input`, `sysop_keys`, `dtr_disable`, `name_prompt` |

Use [`disabled_features::contains`](disabled_features-contains.md) to test a
flag and [`operator|`](operator-or.md) to combine flags. Paging start and
end are minutes after midnight (0 through 1439). The menu stack index
`user_menustackpointer` ranges from 0 through 49.

## Message conversions

Keep the following conversions in order. You may omit trailing conversions,
use an optional width of `4` and write `%%` for a literal percent sign.
Indices start at zero. The binding checks these templates on assignment.

| Template | Conversions |
| --- | --- |
| `time_warning`, `time_left` | `%d` |
| `status_line[1]` | `%s`, `%s`, `%lu` |
| `logfile_messages[5]` | `%d` |
| `logfile_messages[11]`, `logfile_messages[12]` | `%s` |

## Callbacks and components

For the following native members, use [`door_builder::callbacks`](door_builder-callbacks.md)
or the linked builder option. OpenDoors installs and retains the native function
pointers. Supply the corresponding `hooks` member as a C++ callable.

| Native field | C++ interface |
| --- | --- |
| [`od_no_file_func`](../control/customization.md#od_no_file_func) | `hooks::no_file` |
| [`od_before_exit`](../control/customization.md#od_before_exit) | `hooks::before_exit` |
| [`od_cbefore_chat`](../control/customization.md#od_cbefore_chat) | `hooks::before_chat` |
| [`od_cafter_chat`](../control/customization.md#od_cafter_chat) | `hooks::after_chat` |
| [`od_cbefore_shell`](../control/customization.md#od_cbefore_shell) | `hooks::before_shell` |
| [`od_cafter_shell`](../control/customization.md#od_cafter_shell) | `hooks::after_shell` |
| [`od_cmd_line_handler`](../control/customization.md#od_cmd_line_handler) | `hooks::command` |
| [`od_cmd_line_flag_handler`](../control/customization.md#od_cmd_line_flag_handler) | `hooks::command_flag` |
| [`od_cmd_line_help_func`](../control/customization.md#od_cmd_line_help_func) | `hooks::command_help` |
| [`od_config_function`](../control/customization.md#od_config_function) | `hooks::config` |
| [`od_config_callback`](../control/customization.md#od_config_callback) | `hooks::configure` |
| [`od_help_callback`](../control/customization.md#od_help_callback) | `hooks::help` |
| [`od_ker_exec`](../control/customization.md#od_ker_exec) | `hooks::kernel` |
| [`od_local_input`](../control/customization.md#od_local_input) | `hooks::local_input` |
| [`od_time_msg_func`](../control/customization.md#od_time_msg_func) | `hooks::time_message` |
| [`od_config_file`](../control/customization.md#od_config_file) | [`door_builder::configuration()`](door_builder-configuration.md) |
| [`od_logfile`](../control/customization.md#od_logfile) | [`door_builder::enable_logging()`](door_builder-enable_logging.md) |
| [`od_mps`](../control/customization.md#od_mps) | [`door_builder::enable_personalities()`](door_builder-enable_personalities.md) |
| [`od_default_personality`](../control/customization.md#od_default_personality) | [`door_builder::enable_personalities(initial)`](door_builder-enable_personalities.md) |

## Door information path

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `info_path` | `std::string` | 59 | startup | [`info_path`](../control/connection.md#info_path) |

## Serial port settings

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `baud` | `DWORD` |  | startup | [`baud`](../control/connection.md#baud) |
| `connect_speed` | `DWORD` |  | startup | [`od_connect_speed`](../control/connection.md#od_connect_speed) |
| `com_address` | `INT16` |  | startup | [`od_com_address`](../control/connection.md#od_com_address) |
| `com_irq` | `BYTE` |  | startup | [`od_com_irq`](../control/connection.md#od_com_irq) |
| `com_method` | `communication` |  | startup | [`od_com_method`](../control/connection.md#od_com_method) |
| `com_flow_control` | `flow_control` |  | startup | [`od_com_flow_control`](../control/connection.md#od_com_flow_control) |
| `com_rx_buf` | `WORD` |  | startup | [`od_com_rx_buf`](../control/connection.md#od_com_rx_buf) |
| `com_tx_buf` | `WORD` |  | startup | [`od_com_tx_buf`](../control/connection.md#od_com_tx_buf) |
| `com_fifo_trigger` | `BYTE` |  | startup | [`od_com_fifo_trigger`](../control/connection.md#od_com_fifo_trigger) |
| `com_no_fifo` | `BOOL` |  | startup | [`od_com_no_fifo`](../control/connection.md#od_com_no_fifo) |
| `no_fossil` | `BOOL` |  | startup | [`od_no_fossil`](../control/connection.md#od_no_fossil) |
| `use_socket` | `BOOL` |  | startup | [`od_use_socket`](../control/connection.md#od_use_socket) |
| `port` | `INT16` |  | startup | [`port`](../control/connection.md#port) |
| `open_handle` | `DWORD_PTR` |  | startup | [`od_open_handle`](../control/connection.md#od_open_handle) |
| `cp437_to_utf8_out` | `BOOL` |  | startup | [`od_cp437_to_utf8_out`](../control/connection.md#od_cp437_to_utf8_out) |

## Caller and system information

`account_credit` reads the physical signed [account balance](../control/caller.md#user_credit).
The C compatibility macro `user_credit` expands to `user_net_credit`, which
holds network credit. These two tags select the two members independently.

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `system_name` | `std::string` | 39 | both | [`system_name`](../control/caller.md#system_name) |
| `sysop_name` | `std::string` | 39 | both | [`sysop_name`](../control/caller.md#sysop_name) |
| `system_calls` | `INT32` |  | both | [`system_calls`](../control/caller.md#system_calls) |
| `system_last_caller` | `std::string` | 35 | both | [`system_last_caller`](../control/caller.md#system_last_caller) |
| `timelog_start_date` | `std::string` | 8 | both | [`timelog_start_date`](../control/caller.md#timelog_start_date) |
| `timelog_busyperhour` | `std::array<INT16, 24>` |  | both | [`timelog_busyperhour`](../control/caller.md#timelog_busyperhour) |
| `timelog_busyperday` | `std::array<INT16, 7>` |  | both | [`timelog_busyperday`](../control/caller.md#timelog_busyperday) |
| `user_name` | `std::string` | 35 | both | [`user_name`](../control/caller.md#user_name) |
| `user_location` | `std::string` | 25 | both | [`user_location`](../control/caller.md#user_location) |
| `user_password` | `std::string` | 15 | both | [`user_password`](../control/caller.md#user_password) |
| `user_dataphone` | `std::string` | 15 | both | [`user_dataphone`](../control/caller.md#user_dataphone) |
| `user_homephone` | `std::string` | 15 | both | [`user_homephone`](../control/caller.md#user_homephone) |
| `user_lasttime` | `std::string` | 5 | both | [`user_lasttime`](../control/caller.md#user_lasttime) |
| `user_lastdate` | `std::string` | 8 | both | [`user_lastdate`](../control/caller.md#user_lastdate) |
| `user_attribute` | `BYTE` |  | both | [`user_attribute`](../control/caller.md#user_attribute) |
| `user_flags` | `std::array<BYTE, 4>` |  | both | [`user_flags`](../control/caller.md#user_flags) |
| `user_net_credit` | `DWORD` |  | both | [`user_net_credit`](../control/caller.md#user_net_credit) |
| `user_pending` | `DWORD` |  | both | [`user_pending`](../control/caller.md#user_pending) |
| `user_messages` | `WORD` |  | both | [`user_messages`](../control/caller.md#user_messages) |
| `user_lastread` | `DWORD` |  | both | [`user_lastread`](../control/caller.md#user_lastread) |
| `user_security` | `WORD` |  | both | [`user_security`](../control/caller.md#user_security) |
| `user_numcalls` | `DWORD` |  | both | [`user_numcalls`](../control/caller.md#user_numcalls) |
| `user_uploads` | `DWORD` |  | both | [`user_uploads`](../control/caller.md#user_uploads) |
| `user_downloads` | `DWORD` |  | both | [`user_downloads`](../control/caller.md#user_downloads) |
| `user_upk` | `DWORD` |  | both | [`user_upk`](../control/caller.md#user_upk) |
| `user_downk` | `DWORD` |  | both | [`user_downk`](../control/caller.md#user_downk) |
| `user_todayk` | `DWORD` |  | both | [`user_todayk`](../control/caller.md#user_todayk) |
| `user_time_used` | `WORD` |  | both | [`user_time_used`](../control/caller.md#user_time_used) |
| `user_screen_length` | `WORD` |  | startup | [`user_screen_length`](../control/caller.md#user_screen_length) |
| `user_last_pwdchange` | `BYTE` |  | both | [`user_last_pwdchange`](../control/caller.md#user_last_pwdchange) |
| `user_attrib2` | `BYTE` |  | both | [`user_attrib2`](../control/caller.md#user_attrib2) |
| `user_group` | `WORD` |  | both | [`user_group`](../control/caller.md#user_group) |
| `event_status` | `event_state` |  | both | [`event_status`](../control/caller.md#event_status) |
| `event_starttime` | `std::string` | 5 | both | [`event_starttime`](../control/caller.md#event_starttime) |
| `event_errorlevel` | `BYTE` |  | both | [`event_errorlevel`](../control/caller.md#event_errorlevel) |
| `event_days` | `BYTE` |  | both | [`event_days`](../control/caller.md#event_days) |
| `event_force` | `BYTE` |  | both | [`event_force`](../control/caller.md#event_force) |
| `event_last_run` | `std::string` | 8 | both | [`event_last_run`](../control/caller.md#event_last_run) |
| `user_netmailentered` | `BYTE` |  | both | [`user_netmailentered`](../control/caller.md#user_netmailentered) |
| `user_echomailentered` | `BYTE` |  | both | [`user_echomailentered`](../control/caller.md#user_echomailentered) |
| `user_logintime` | `std::string` | 5 | both | [`user_logintime`](../control/caller.md#user_logintime) |
| `user_logindate` | `std::string` | 8 | both | [`user_logindate`](../control/caller.md#user_logindate) |
| `user_timelimit` | `INT16` |  | startup | [`user_timelimit`](../control/caller.md#user_timelimit) |
| `user_loginsec` | `INT32` |  | both | [`user_loginsec`](../control/caller.md#user_loginsec) |
| `account_credit` | `INT32` |  | both | [`user_credit`](../control/caller.md#user_credit) |
| `user_num` | `WORD` |  | both | [`user_num`](../control/caller.md#user_num) |
| `user_readthru` | `INT16` |  | both | [`user_readthru`](../control/caller.md#user_readthru) |
| `user_numpages` | `INT16` |  | both | [`user_numpages`](../control/caller.md#user_numpages) |
| `user_downlimit` | `INT16` |  | both | [`user_downlimit`](../control/caller.md#user_downlimit) |
| `user_timeofcreation` | `std::string` | 5 | both | [`user_timeofcreation`](../control/caller.md#user_timeofcreation) |
| `user_logonpassword` | `std::string` | 15 | both | [`user_logonpassword`](../control/caller.md#user_logonpassword) |
| `user_wantchat` | `BYTE` |  | both | [`user_wantchat`](../control/caller.md#user_wantchat) |
| `user_ansi` | `BYTE` |  | both | [`user_ansi`](../control/caller.md#user_ansi) |
| `user_deducted_time` | `INT16` |  | both | [`user_deducted_time`](../control/caller.md#user_deducted_time) |
| `user_menustack` | `std::array<std::string, 50>` | 8 | both | [`user_menustack`](../control/caller.md#user_menustack) |
| `user_menustackpointer` | `BYTE` |  | both | [`user_menustackpointer`](../control/caller.md#user_menustackpointer) |
| `user_handle` | `std::string` | 35 | both | [`user_handle`](../control/caller.md#user_handle) |
| `user_comment` | `std::string` | 80 | both | [`user_comment`](../control/caller.md#user_comment) |
| `user_firstcall` | `std::string` | 8 | both | [`user_firstcall`](../control/caller.md#user_firstcall) |
| `user_combinedrecord` | `std::array<BYTE, 200>` |  | both | [`user_combinedrecord`](../control/caller.md#user_combinedrecord) |
| `user_birthday` | `std::string` | 8 | both | [`user_birthday`](../control/caller.md#user_birthday) |
| `user_subdate` | `std::string` | 8 | both | [`user_subdate`](../control/caller.md#user_subdate) |
| `user_screenwidth` | `BYTE` |  | startup | [`user_screenwidth`](../control/caller.md#user_screenwidth) |
| `user_language` | `BYTE` |  | both | [`user_language`](../control/caller.md#user_language) |
| `user_date_format` | `BYTE` |  | both | [`user_date_format`](../control/caller.md#user_date_format) |
| `user_forward_to` | `std::string` | 35 | both | [`user_forward_to`](../control/caller.md#user_forward_to) |
| `user_error_free` | `BYTE` |  | both | [`user_error_free`](../control/caller.md#user_error_free) |
| `sysop_next` | `BYTE` |  | both | [`sysop_next`](../control/runtime.md#sysop_next) |
| `user_emsi_session` | `BYTE` |  | both | [`user_emsi_session`](../control/caller.md#user_emsi_session) |
| `user_emsi_crtdef` | `std::string` | 40 | both | [`user_emsi_crtdef`](../control/caller.md#user_emsi_crtdef) |
| `user_emsi_protocols` | `std::string` | 40 | both | [`user_emsi_protocols`](../control/caller.md#user_emsi_protocols) |
| `user_emsi_capabilities` | `std::string` | 40 | both | [`user_emsi_capabilities`](../control/caller.md#user_emsi_capabilities) |
| `user_emsi_requests` | `std::string` | 40 | both | [`user_emsi_requests`](../control/caller.md#user_emsi_requests) |
| `user_emsi_software` | `std::string` | 40 | both | [`user_emsi_software`](../control/caller.md#user_emsi_software) |
| `user_hold_attr1` | `BYTE` |  | both | [`user_hold_attr1`](../control/caller.md#user_hold_attr1) |
| `user_hold_attr2` | `BYTE` |  | both | [`user_hold_attr2`](../control/caller.md#user_hold_attr2) |
| `user_hold_len` | `BYTE` |  | both | [`user_hold_len`](../control/caller.md#user_hold_len) |
| `user_reasonforchat` | `std::string` | 77 | both | [`user_reasonforchat`](../control/caller.md#user_reasonforchat) |
| `user_callsign` | `std::string` | 11 | both | [`user_callsign`](../control/caller.md#user_callsign) |
| `user_msg_area` | `WORD` |  | both | [`user_msg_area`](../control/caller.md#user_msg_area) |
| `user_file_area` | `WORD` |  | both | [`user_file_area`](../control/caller.md#user_file_area) |
| `user_protocol` | `char` |  | both | [`user_protocol`](../control/caller.md#user_protocol) |
| `user_file_group` | `WORD` |  | both | [`user_file_group`](../control/caller.md#user_file_group) |
| `user_last_birthday_check` | `BYTE` |  | both | [`user_last_birthday_check`](../control/caller.md#user_last_birthday_check) |
| `user_sex` | `char` |  | both | [`user_sex`](../control/caller.md#user_sex) |
| `user_xi_record` | `DWORD` |  | both | [`user_xi_record`](../control/caller.md#user_xi_record) |
| `user_msg_group` | `WORD` |  | both | [`user_msg_group`](../control/caller.md#user_msg_group) |
| `user_avatar` | `BYTE` |  | both | [`user_avatar`](../control/caller.md#user_avatar) |
| `user_org` | `std::string` | 50 | both | [`user_org`](../control/caller.md#user_org) |
| `user_address` | `std::array<std::string, 3>` | 50 | both | [`user_address`](../control/caller.md#user_address) |
| `user_pwd_crc` | `INT32` |  | both | [`user_pwd_crc`](../control/caller.md#user_pwd_crc) |
| `user_logon_pwd_crc` | `INT32` |  | both | [`user_logon_pwd_crc`](../control/caller.md#user_logon_pwd_crc) |
| `user_last_cost_menu` | `std::string` | 8 | both | [`user_last_cost_menu`](../control/caller.md#user_last_cost_menu) |
| `user_menu_cost` | `WORD` |  | both | [`user_menu_cost`](../control/caller.md#user_menu_cost) |
| `user_rip` | `BYTE` |  | both | [`user_rip`](../control/caller.md#user_rip) |
| `user_rip_ver` | `BYTE` |  | both | [`user_rip_ver`](../control/caller.md#user_rip_ver) |
| `user_attrib3` | `BYTE` |  | both | [`user_attrib3`](../control/caller.md#user_attrib3) |
| `user_expert` | `BOOL` |  | both | [`user_expert`](../control/caller.md#user_expert) |
| `system_last_handle` | `std::string` | 35 | both | [`system_last_handle`](../control/caller.md#system_last_handle) |

## Door information file statistics

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `info_type` | `drop_format` |  | read only | [`od_info_type`](../control/connection.md#od_info_type) |
| `extended_info` | `BYTE` |  | read only | [`od_extended_info`](../control/connection.md#od_extended_info) |
| `node` | `WORD` |  | startup | [`od_node`](../control/connection.md#od_node) |
| `ra_info` | `BYTE` |  | read only | [`od_ra_info`](../control/connection.md#od_ra_info) |

## Current program settings

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `always_clear` | `BOOL` |  | live | [`od_always_clear`](../control/customization.md#od_always_clear) |
| `force_local` | `BOOL` |  | startup | [`od_force_local`](../control/customization.md#od_force_local) |
| `chat_active` | `BOOL` |  | read only | [`od_chat_active`](../control/runtime.md#od_chat_active) |
| `current_statusline` | `BOOL` |  | read only | [`od_current_statusline`](../control/runtime.md#od_current_statusline) |
| `error` | `INT16` |  | read only | [`od_error`](../control/runtime.md#od_error) |
| `last_input` | `BYTE` |  | read only | [`od_last_input`](../control/runtime.md#od_last_input) |
| `logfile_disable` | `BOOL` |  | both | [`od_logfile_disable`](../control/customization.md#od_logfile_disable) |
| `logfile_name` | `std::string` | 79 | startup | [`od_logfile_name`](../control/customization.md#od_logfile_name) |
| `maxtime` | `WORD` |  | startup | [`od_maxtime`](../control/customization.md#od_maxtime) |
| `maxtime_deduction` | `INT16` |  | read only | [`od_maxtime_deduction`](../control/runtime.md#od_maxtime_deduction) |
| `okaytopage` | `paging` |  | live | [`od_okaytopage`](../control/runtime.md#od_okaytopage) |
| `pagestartmin` | `INT16` |  | live | [`od_pagestartmin`](../control/runtime.md#od_pagestartmin) |
| `pageendmin` | `INT16` |  | live | [`od_pageendmin`](../control/runtime.md#od_pageendmin) |
| `page_pausing` | `BOOL` |  | live | [`od_page_pausing`](../control/runtime.md#od_page_pausing) |
| `page_statusline` | `INT16` |  | both | [`od_page_statusline`](../control/runtime.md#od_page_statusline) |
| `user_keyboard_on` | `BOOL` |  | both | [`od_user_keyboard_on`](../control/runtime.md#od_user_keyboard_on) |
| `update_status_now` | `BOOL` |  | both | [`od_update_status_now`](../control/runtime.md#od_update_status_now) |
| `cur_attrib` | `INT16` |  | read only | [`od_cur_attrib`](../control/runtime.md#od_cur_attrib) |

## OpenDoors customization settings

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `box_chars` | `std::array<char, 8>` |  | both | [`od_box_chars`](../control/customization.md#od_box_chars) |
| `cfg_text` | `std::array<std::string, 49>` | 32 | both | [`od_cfg_text`](../control/customization.md#od_cfg_text) |
| `cfg_lines` | `std::array<std::string, 25>` | 32 | both | [`od_cfg_lines`](../control/customization.md#od_cfg_lines) |
| `configuration_path` | `std::string` |  | startup | [`od_config_filename`](../control/customization.md#od_config_filename) |
| `color_char` | `char` |  | live | [`od_color_char`](../control/customization.md#od_color_char) |
| `color_delimiter` | `char` |  | live | [`od_color_delimiter`](../control/customization.md#od_color_delimiter) |
| `color_names` | `std::array<std::string, 12>` | 32 | both | [`od_color_names`](../control/customization.md#od_color_names) |
| `clear_on_exit` | `BOOL` |  | live | [`od_clear_on_exit`](../control/customization.md#od_clear_on_exit) |
| `default_rip_win` | `BOOL` |  | both | [`od_default_rip_win`](../control/customization.md#od_default_rip_win) |
| `disable` | `disabled_features` |  | both | [`od_disable`](../control/customization.md#od_disable) |
| `disable_dtr` | `std::string` | 39 | both | [`od_disable_dtr`](../control/customization.md#od_disable_dtr) |
| `disable_inactivity` | `BOOL` |  | both | [`od_disable_inactivity`](../control/customization.md#od_disable_inactivity) |
| `emu_simulate_modem` | `BOOL` |  | both | [`od_emu_simulate_modem`](../control/customization.md#od_emu_simulate_modem) |
| `errorlevel` | `std::array<BYTE, 8>` |  | startup | [`od_errorlevel`](../control/customization.md#od_errorlevel) |
| `full_color` | `BOOL` |  | both | [`od_full_color`](../control/customization.md#od_full_color) |
| `full_put` | `BOOL` |  | both | [`od_full_put`](../control/customization.md#od_full_put) |
| `in_buf_size` | `WORD` |  | startup | [`od_in_buf_size`](../control/customization.md#od_in_buf_size) |
| `inactivity` | `INT16` |  | startup | [`od_inactivity`](../control/customization.md#od_inactivity) |
| `inactive_warning` | `INT16` |  | startup | [`od_inactive_warning`](../control/runtime.md#od_inactive_warning) |
| `internal_debug` | `BOOL` |  | both | [`od_internal_debug`](../control/customization.md#od_internal_debug) |
| `max_key_latency` | `tODMilliSec` |  | both | [`od_max_key_latency`](../control/runtime.md#od_max_key_latency) |
| `list_pause` | `char` |  | both | [`od_list_pause`](../control/customization.md#od_list_pause) |
| `list_stop` | `char` |  | both | [`od_list_stop`](../control/customization.md#od_list_stop) |
| `logfile_messages` | `std::array<std::string, 14>` |  | both | [`od_logfile_messages`](../control/customization.md#od_logfile_messages) |
| `nocopyright` | `BOOL` |  | both | [`od_nocopyright`](../control/customization.md#od_nocopyright) |
| `noexit` | `BOOL` |  | read only | [`od_noexit`](../control/customization.md#od_noexit) |
| `no_ra_codes` | `BOOL` |  | live | [`od_no_ra_codes`](../control/customization.md#od_no_ra_codes) |
| `page_len` | `BYTE` |  | live | [`od_page_len`](../control/customization.md#od_page_len) |
| `prog_copyright` | `std::string` | 39 | both | [`od_prog_copyright`](../control/customization.md#od_prog_copyright) |
| `prog_name` | `std::string` | 39 | both | [`od_prog_name`](../control/customization.md#od_prog_name) |
| `prog_version` | `std::string` | 39 | both | [`od_prog_version`](../control/customization.md#od_prog_version) |
| `reg_key` | `DWORD` |  | both | [`od_reg_key`](../control/customization.md#od_reg_key) |
| `reg_name` | `std::string` | 35 | both | [`od_reg_name`](../control/customization.md#od_reg_name) |
| `silent_mode` | `BOOL` |  | startup | [`od_silent_mode`](../control/runtime.md#od_silent_mode) |
| `status_on` | `BOOL` |  | both | [`od_status_on`](../control/customization.md#od_status_on) |
| `spawn_freeze_time` | `BOOL` |  | both | [`od_spawn_freeze_time`](../control/customization.md#od_spawn_freeze_time) |
| `swapping_disable` | `BOOL` |  | both | [`od_swapping_disable`](../control/customization.md#od_swapping_disable) |
| `swapping_noems` | `BOOL` |  | both | [`od_swapping_noems`](../control/customization.md#od_swapping_noems) |
| `swapping_path` | `std::string` | 79 | both | [`od_swapping_path`](../control/customization.md#od_swapping_path) |

## OpenDoors function key customizations

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `key_chat` | `WORD` |  | both | [`key_chat`](../control/customization.md#key_chat) |
| `key_dosshell` | `WORD` |  | both | [`key_dosshell`](../control/customization.md#key_dosshell) |
| `key_drop2bbs` | `WORD` |  | both | [`key_drop2bbs`](../control/customization.md#key_drop2bbs) |
| `key_hangup` | `WORD` |  | both | [`key_hangup`](../control/customization.md#key_hangup) |
| `key_keyboardoff` | `WORD` |  | both | [`key_keyboardoff`](../control/customization.md#key_keyboardoff) |
| `key_lesstime` | `WORD` |  | both | [`key_lesstime`](../control/customization.md#key_lesstime) |
| `key_lockout` | `WORD` |  | both | [`key_lockout`](../control/customization.md#key_lockout) |
| `key_moretime` | `WORD` |  | both | [`key_moretime`](../control/customization.md#key_moretime) |
| `key_status` | `std::array<WORD, 9>` |  | both | [`key_status`](../control/customization.md#key_status) |
| `key_sysopnext` | `WORD` |  | both | [`key_sysopnext`](../control/customization.md#key_sysopnext) |

## Additional function keys

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `num_keys` | `BYTE` |  | read only | [`od_num_keys`](../control/customization.md#od_num_keys) |
| `hot_key` | `std::array<INT16, 16>` |  | read only | [`od_hot_key`](../control/customization.md#od_hot_key) |
| `last_hot` | `INT16` |  | read only | [`od_last_hot`](../control/runtime.md#od_last_hot) |

## OpenDoors prompt customizations

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `after_chat` | `std::string` |  | live | [`od_after_chat`](../control/customization.md#od_after_chat) |
| `after_shell` | `std::string` |  | live | [`od_after_shell`](../control/customization.md#od_after_shell) |
| `before_chat` | `std::string` |  | live | [`od_before_chat`](../control/customization.md#od_before_chat) |
| `before_shell` | `std::string` |  | live | [`od_before_shell`](../control/customization.md#od_before_shell) |
| `chat_reason` | `std::string` |  | live | [`od_chat_reason`](../control/customization.md#od_chat_reason) |
| `continue_prompt` | `std::string` |  | live | [`od_continue`](../control/customization.md#od_continue) |
| `continue_yes` | `char` |  | live | [`od_continue_yes`](../control/customization.md#od_continue_yes) |
| `continue_no` | `char` |  | live | [`od_continue_no`](../control/customization.md#od_continue_no) |
| `continue_nonstop` | `char` |  | live | [`od_continue_nonstop`](../control/customization.md#od_continue_nonstop) |
| `day` | `std::array<std::string, 7>` |  | live | [`od_day`](../control/customization.md#od_day) |
| `hanging_up` | `std::string` |  | live | [`od_hanging_up`](../control/customization.md#od_hanging_up) |
| `exiting` | `std::string` |  | live | [`od_exiting`](../control/customization.md#od_exiting) |
| `help_text` | `std::string` |  | live | [`od_help_text`](../control/customization.md#od_help_text) |
| `help_text2` | `std::string` |  | live | [`od_help_text2`](../control/customization.md#od_help_text2) |
| `inactivity_timeout` | `std::string` |  | live | [`od_inactivity_timeout`](../control/customization.md#od_inactivity_timeout) |
| `inactivity_warning` | `std::string` |  | live | [`od_inactivity_warning`](../control/customization.md#od_inactivity_warning) |
| `month` | `std::array<std::string, 12>` |  | live | [`od_month`](../control/customization.md#od_month) |
| `no_keyboard` | `std::string` |  | live | [`od_no_keyboard`](../control/customization.md#od_no_keyboard) |
| `no_sysop` | `std::string` |  | live | [`od_no_sysop`](../control/customization.md#od_no_sysop) |
| `no_response` | `std::string` |  | live | [`od_no_response`](../control/customization.md#od_no_response) |
| `no_time` | `std::string` |  | live | [`od_no_time`](../control/customization.md#od_no_time) |
| `offline` | `std::string` |  | live | [`od_offline`](../control/customization.md#od_offline) |
| `paging` | `std::string` |  | live | [`od_paging`](../control/customization.md#od_paging) |
| `press_key` | `std::string` |  | live | [`od_press_key`](../control/customization.md#od_press_key) |
| `sending_rip` | `std::string` |  | live | [`od_sending_rip`](../control/customization.md#od_sending_rip) |
| `status_line` | `std::array<std::string, 3>` |  | live | [`od_status_line`](../control/customization.md#od_status_line) |
| `sysop_next_prompt` | `std::string` |  | live | [`od_sysop_next`](../control/customization.md#od_sysop_next) |
| `time_left` | `std::string` |  | live | [`od_time_left`](../control/customization.md#od_time_left) |
| `time_warning` | `std::string` | 73 | live | [`od_time_warning`](../control/customization.md#od_time_warning) |
| `want_chat` | `std::string` |  | live | [`od_want_chat`](../control/customization.md#od_want_chat) |
| `command_help` | `std::string` |  | both | [`od_cmd_line_help`](../control/customization.md#od_cmd_line_help) |

## OpenDoors color customizations

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `chat_color1` | `BYTE` |  | both | [`od_chat_color1`](../control/customization.md#od_chat_color1) |
| `chat_color2` | `BYTE` |  | both | [`od_chat_color2`](../control/customization.md#od_chat_color2) |
| `list_comment_col` | `BYTE` |  | both | [`od_list_comment_col`](../control/customization.md#od_list_comment_col) |
| `list_name_col` | `BYTE` |  | both | [`od_list_name_col`](../control/customization.md#od_list_name_col) |
| `list_offline_col` | `BYTE` |  | both | [`od_list_offline_col`](../control/customization.md#od_list_offline_col) |
| `list_size_col` | `BYTE` |  | both | [`od_list_size_col`](../control/customization.md#od_list_size_col) |
| `list_title_col` | `BYTE` |  | both | [`od_list_title_col`](../control/customization.md#od_list_title_col) |
| `local_win_col` | `BYTE` |  | both | [`od_local_win_col`](../control/customization.md#od_local_win_col) |
| `continue_col` | `BYTE` |  | both | [`od_continue_col`](../control/customization.md#od_continue_col) |
| `menu_title_col` | `BYTE` |  | both | [`od_menu_title_col`](../control/customization.md#od_menu_title_col) |
| `menu_border_col` | `BYTE` |  | both | [`od_menu_border_col`](../control/customization.md#od_menu_border_col) |
| `menu_text_col` | `BYTE` |  | both | [`od_menu_text_col`](../control/customization.md#od_menu_text_col) |
| `menu_key_col` | `BYTE` |  | both | [`od_menu_key_col`](../control/customization.md#od_menu_key_col) |
| `menu_highlight_col` | `BYTE` |  | both | [`od_menu_highlight_col`](../control/customization.md#od_menu_highlight_col) |
| `menu_highkey_col` | `BYTE` |  | both | [`od_menu_highkey_col`](../control/customization.md#od_menu_highkey_col) |

## Windows settings

| Tag | Value type | Byte limit | Write | Native field |
| --- | --- | --- | --- | --- |
| `app_icon` | `HICON` |  | startup | [`od_app_icon`](../control/customization.md#od_app_icon) |
| `cmd_show` | `int` |  | startup | [`od_cmd_show`](../control/customization.md#od_cmd_show) |
