package opendoors

// Settings is a detached copy of the session records, policy and display settings.
// State contains observations maintained by the library.
type Settings struct {
	Connection ConnectionSettings
	System     SystemSettings
	Caller     CallerSettings
	Event      EventSettings
	Options    SessionOptions
	State      SessionState
	Keys       KeyBindings
	Prompts    Prompts
	Colors     DisplayColors
	Windows    WindowsSettings
}

// ConnectionSettings groups transport options and launcher reports. Set startup options in Setup.BeforeInit.
type ConnectionSettings struct {
	DropFile       string              `od:"info_path"`            // Launcher file or directory search path. Configure before discovery.
	Baud           uint32              `od:"baud"`                 // Communications line rate in bits per second. Zero normally selects local operation.
	ConnectSpeed   uint32              `od:"od_connect_speed"`     // Reported peer connection speed in bits per second, which can differ from a locked port rate.
	Address        int16               `od:"od_com_address"`       // Direct DOS UART base I/O address. Legacy field on Go hosts.
	IRQ            byte                `od:"od_com_irq"`           // Direct DOS UART interrupt line. Zero requests a default.
	Method         CommunicationMethod `od:"od_com_method"`        // Transport selected during startup. Zero is possible without a remote connection.
	FlowControl    byte                `od:"od_com_flow_control"`  // Port handshake preference. Use DefaultFlow, RTSCTSFlow or NoFlow.
	ReceiveBuffer  uint16              `od:"od_com_rx_buf"`        // Requested receive buffer size in bytes for a numbered port.
	TransmitBuffer uint16              `od:"od_com_tx_buf"`        // Requested transmit buffer size in bytes for a numbered port.
	FIFOTrigger    byte                `od:"od_com_fifo_trigger"`  // Receive threshold for a legacy 16550 UART.
	NoFIFO         bool                `od:"od_com_no_fifo"`       // Disable the legacy direct UART FIFO.
	NoFossil       bool                `od:"od_no_fossil"`         // Bypass automatic DOS FOSSIL driver selection.
	UseSocket      bool                `od:"od_use_socket"`        // Interpret the supplied open handle as a connected socket.
	Port           int16               `od:"port"`                 // Zero-based serial port. Use Setup.Port for an explicit COM1 override.
	OpenHandle     uintptr             `od:"od_open_handle"`       // Inherited communications handle. Its ownership and lifetime follow the launcher.
	UTF8           bool                `od:"od_cp437_to_utf8_out"` // Convert outgoing CP437 display text to UTF-8 on supported transports.
	InfoType       DropFormat          `od:"od_info_type"`         // Format selected by the launcher reader. Determines record interpretation and write-back.
	ExtendedInfo   byte                `od:"od_extended_info"`     // Nonzero when extended binary EXITINFO information was read.
	Node           uint16              `od:"od_node"`              // One-based node number. Zero leaves selection to the launcher at startup.
	RAInfo         byte                `od:"od_ra_info"`           // Nonzero for RemoteAccess 1.x or 2.x extended EXITINFO layouts.
}

// SystemSettings groups BBS identity and traffic counters.
type SystemSettings struct {
	Name        string    `od:"system_name"`         // BBS name supplied by the host.
	SysopName   string    `od:"sysop_name"`          // Name of the system operator.
	Calls       int32     `od:"system_calls"`        // System-wide call count from EXITINFO.
	LastCaller  string    `od:"system_last_caller"`  // Previous caller’s name.
	StartDate   string    `od:"timelog_start_date"`  // Starting date of the BBS traffic log.
	BusyPerHour [24]int16 `od:"timelog_busyperhour"` // Hourly traffic counters indexed by hour 0 through 23.
	BusyPerDay  [7]int16  `od:"timelog_busyperday"`  // Daily traffic counters indexed from Sunday through Saturday.
	SysopNext   byte      `od:"sysop_next"`          // Nonzero requests that the BBS reserve the next session for the sysop.
	LastHandle  string    `od:"system_last_handle"`  // Previous caller’s alias in RemoteAccess 2.x.
}

// CallerSettings groups private caller data. Available fields depend on the drop file.
type CallerSettings struct {
	Name                   string     `od:"user_name"`                // Current caller’s name. Use Door.User for an identity snapshot.
	Location               string     `od:"user_location"`            // Caller’s city or other location text.
	Password               string     `od:"user_password"`            // BBS password field when supplied. Keep private.
	DataPhone              string     `od:"user_dataphone"`           // Data or business telephone number.
	HomePhone              string     `od:"user_homephone"`           // Home telephone number from the caller record.
	LastTime               string     `od:"user_lasttime"`            // Time of the previous call, normally HH:MM.
	LastDate               string     `od:"user_lastdate"`            // Date of the previous call in the host’s format.
	Attribute              byte       `od:"user_attribute"`           // First EXITINFO attribute mask, including the screen-clearing preference.
	Flags                  [4]byte    `od:"user_flags"`               // Four bytes of BBS-defined access flags.
	NetCredit              uint32     `od:"user_net_credit"`          // Remaining NetMail credit.
	AccountCredit          uint32     `od:"user_account_credit"`      // Separate session credit in pre-RA2 EXITINFO records.
	Pending                uint32     `od:"user_pending"`             // Value of NetMail written by this caller and pending processing.
	Messages               uint16     `od:"user_messages"`            // Total messages written by the caller.
	LastRead               uint32     `od:"user_lastread"`            // Highest message number read.
	Security               uint16     `od:"user_security"`            // Current numeric BBS access level.
	Calls                  uint32     `od:"user_numcalls"`            // Number of calls made by this user.
	Uploads                uint32     `od:"user_uploads"`             // Files uploaded by the caller.
	Downloads              uint32     `od:"user_downloads"`           // Files downloaded by the caller.
	UploadKB               uint32     `od:"user_upk"`                 // Total uploaded kilobytes.
	DownloadKB             uint32     `od:"user_downk"`               // Total downloaded kilobytes.
	TodayKB                uint32     `od:"user_todayk"`              // Kilobytes downloaded today.
	TimeUsed               uint16     `od:"user_time_used"`           // Elapsed BBS session minutes reported by EXITINFO.
	ScreenLength           uint16     `od:"user_screen_length"`       // Reported terminal rows. Use Door.Terminal for the active screen size.
	LastPasswordChange     byte       `od:"user_last_pwdchange"`      // Calls since the last password change.
	Attrib2                byte       `od:"user_attrib2"`             // Second EXITINFO caller attribute mask.
	Group                  uint16     `od:"user_group"`               // Caller’s RemoteAccess group number.
	NetmailEntered         byte       `od:"user_netmailentered"`      // Nonzero when new NetMail has been entered.
	EchomailEntered        byte       `od:"user_echomailentered"`     // Nonzero when new EchoMail has been entered.
	LoginTime              string     `od:"user_logintime"`           // Time of the current BBS login, normally HH:MM.
	LoginDate              string     `od:"user_logindate"`           // Date of the current BBS login.
	Minutes                int16      `od:"user_timelimit"`           // Remaining door minutes. Prefer Door.TimeRemaining and Door.SetTimeRemaining.
	LoginSecurity          int32      `od:"user_loginsec"`            // Security level at login from EXITINFO.BBS.
	Number                 uint16     `od:"user_num"`                 // BBS user database record number. Numbering depends on the host.
	ReadThrough            int16      `od:"user_readthru"`            // Raw signed EXITINFO read-through value.
	Pages                  int16      `od:"user_numpages"`            // Number of requests to page the operator.
	DownloadLimit          int16      `od:"user_downlimit"`           // Download allowance for this call in kilobytes.
	CreatedAt              string     `od:"user_timeofcreation"`      // Creation time recorded by EXITINFO.
	LogonPassword          string     `od:"user_logonpassword"`       // Password captured at login. Keep private.
	WantsChat              byte       `od:"user_wantchat"`            // Nonzero when the caller has requested chat.
	ANSI                   byte       `od:"user_ansi"`                // Nonzero permits ANSI terminal commands.
	DeductedTime           int16      `od:"user_deducted_time"`       // Time deducted during this call in extended RemoteAccess records.
	MenuStack              [50]string `od:"user_menustack"`           // BBS menu history with up to 50 menu names.
	MenuDepth              byte       `od:"user_menustackpointer"`    // Top of the BBS menu stack. Changes may not exceed 50.
	Alias                  string     `od:"user_handle"`              // Caller’s handle when available.
	Comment                string     `od:"user_comment"`             // Operator’s private note about this caller.
	FirstCall              string     `od:"user_firstcall"`           // First call date from the host.
	CombinedRecord         [200]byte  `od:"user_combinedrecord"`      // Bitmap of combined message areas, starting with the low bit of byte zero.
	Birthday               string     `od:"user_birthday"`            // Birth date used by supported status displays.
	SubscriptionExpiryDate string     `od:"user_subdate"`             // Subscription expiration date in the host’s date format.
	ScreenWidth            uint16     `od:"user_screenwidth"`         // Reported terminal columns. Use Door.Terminal for the active width.
	Language               byte       `od:"user_language"`            // RemoteAccess language table index.
	DateFormat             byte       `od:"user_date_format"`         // RemoteAccess date display selector.
	ForwardTo              string     `od:"user_forward_to"`          // RemoteAccess message forwarding destination.
	ErrorFree              byte       `od:"user_error_free"`          // Nonzero denotes a connection reported as error-corrected.
	EMSISession            byte       `od:"user_emsi_session"`        // IEMSI session flag from RemoteAccess.
	EMSICRT                string     `od:"user_emsi_crtdef"`         // IEMSI terminal definition.
	EMSIProtocols          string     `od:"user_emsi_protocols"`      // Transfer protocols reported by the IEMSI client.
	EMSICapabilities       string     `od:"user_emsi_capabilities"`   // Client capability list from the IEMSI handshake.
	EMSIRequests           string     `od:"user_emsi_requests"`       // Client requests from the IEMSI handshake.
	EMSISoftware           string     `od:"user_emsi_software"`       // IEMSI client software identification.
	HoldAttr1              byte       `od:"user_hold_attr1"`          // First held-message attribute byte.
	HoldAttr2              byte       `od:"user_hold_attr2"`          // Second held-message attribute byte.
	HoldLen                byte       `od:"user_hold_len"`            // Raw held-message length byte.
	ChatReason             string     `od:"user_reasonforchat"`       // Reason given for requesting an operator chat.
	CallSign               string     `od:"user_callsign"`            // Caller’s amateur radio call sign.
	MsgArea                uint16     `od:"user_msg_area"`            // Current message area number.
	FileArea               uint16     `od:"user_file_area"`           // Current file area number.
	Protocol               byte       `od:"user_protocol"`            // RemoteAccess default transfer protocol selector.
	FileGroup              uint16     `od:"user_file_group"`          // Current file group number.
	LastBirthdayCheck      byte       `od:"user_last_birthday_check"` // RemoteAccess last date-of-birth check byte.
	Sex                    byte       `od:"user_sex"`                 // Single-byte value supplied by the BBS.
	UserXIRecord           uint32     `od:"user_xi_record"`           // RemoteAccess auxiliary record number in USERSXI.BBS. Use Number for the main user record.
	MsgGroup               uint16     `od:"user_msg_group"`           // Current message group number.
	Avatar                 byte       `od:"user_avatar"`              // Nonzero permits AVATAR terminal commands.
	Organization           string     `od:"user_org"`                 // Organization from the extended caller record.
	Address                [3]string  `od:"user_address"`             // Up to three postal address lines.
	PasswordCRC            int32      `od:"user_pwd_crc"`             // Stored RemoteAccess password checksum. Keep private.
	LogonPasswordCRC       int32      `od:"user_logon_pwd_crc"`       // Password checksum at login. Keep private.
	LastCostMenu           string     `od:"user_last_cost_menu"`      // Base name of the last chargeable menu.
	MenuCost               uint16     `od:"user_menu_cost"`           // Cost per minute associated with LastCostMenu.
	RIP                    byte       `od:"user_rip"`                 // Nonzero when RIP graphics are active.
	RIPVer                 byte       `od:"user_rip_ver"`             // Raw RIP version byte supplied by RemoteAccess.
	Attrib3                byte       `od:"user_attrib3"`             // Third RemoteAccess caller attribute mask.
	Expert                 bool       `od:"user_expert"`              // Expert mode preference from TRIBBS.SYS.
}

// EventSettings describes the next scheduled BBS event recorded by EXITINFO.
type EventSettings struct {
	Status     byte   `od:"event_status"`     // EventDeleted, EventEnabled or EventDisabled for the next BBS event.
	StartTime  string `od:"event_starttime"`  // Scheduled event time, normally HH:MM.
	ErrorLevel byte   `od:"event_errorlevel"` // BBS error level associated with this event.
	Days       byte   `od:"event_days"`       // Day mask with Sunday in bit zero and Saturday in bit six.
	Force      byte   `od:"event_force"`      // Nonzero for a forced event.
	LastRun    string `od:"event_last_run"`   // Date when the BBS event last ran.
}

// SessionOptions groups startup preferences, live policies, and message templates.
type SessionOptions struct {
	AlwaysClear       bool         `od:"od_always_clear"`       // True after initialization. Set false to honor the caller’s clearing preference.
	ForceLocal        bool         `od:"od_force_local"`        // Request local operation before startup. Prefer Config.Local.
	LogDisabled       bool         `od:"od_logfile_disable"`    // Suppress native activity log operations.
	LogFile           string       `od:"od_logfile_name"`       // Activity log path. Changing it cannot redirect an open stream.
	MaxMinutes        uint16       `od:"od_maxtime"`            // Initial per-door time cap in minutes. Zero removes the cap.
	Paging            PagePolicy   `od:"od_okaytopage"`         // Allow, deny or schedule operator pages using PagePolicy.
	PageStartMinute   int16        `od:"od_pagestartmin"`       // First permitted minute after midnight, inclusive. Initially 480.
	PageEndMinute     int16        `od:"od_pageendmin"`         // End of the daily paging interval, exclusive. Initially 1320.
	PagePausing       bool         `od:"od_page_pausing"`       // Pause long file displays and listings at screen boundaries.
	PageStatusline    int16        `od:"od_page_statusline"`    // Status display to show while paging the sysop.
	UserKeyboardOn    bool         `od:"od_user_keyboard_on"`   // Admit remote keystrokes into the input queue.
	UpdateStatusNow   bool         `od:"od_update_status_now"`  // Request a full status redraw on the next kernel pass.
	BoxChars          [8]byte      `od:"od_box_chars"`          // CP437 border characters indexed by the Box constants.
	Keywords          [49]string   `od:"od_cfg_text"`           // Native configuration keyword names indexed in parser order.
	DropLines         [25]string   `od:"od_cfg_lines"`          // Keywords for a custom drop-file definition.
	ConfigFile        string       `od:"od_config_filename"`    // Configuration filename. Use Setup to enable configuration processing.
	ColorChar         byte         `od:"od_color_char"`         // Compact attribute marker for PrintMarkup. Zero disables it.
	ColorDelimiter    byte         `od:"od_color_delimiter"`    // Named color delimiter for PrintMarkup. Defaults to backtick.
	ColorNames        [12]string   `od:"od_color_names"`        // Uppercase names used by ParseAttribute and PrintMarkup.
	ClearOnExit       bool         `od:"od_clear_on_exit"`      // Clear the output screen during shutdown. Initially true.
	DefaultRIPWindow  bool         `od:"od_default_rip_win"`    // Keep the default RIP text window instead of selecting 23 lines on reset.
	Disabled          DisableFlags `od:"od_disable"`            // Bitmask of native features to suppress.
	DisableDTR        string       `od:"od_disable_dtr"`        // Modem command string for disabling the response to DTR during handoff.
	DisableInactivity bool         `od:"od_disable_inactivity"` // Temporarily suppress inactivity warnings and shutdown.
	EmuSimulateModem  bool         `od:"od_emu_simulate_modem"` // Pace emulated display and file output at the connection speed.
	ExitLevels        [8]byte      `od:"od_errorlevel"`         // Native shutdown codes indexed by the Exit constants.
	FullColor         bool         `od:"od_full_color"`         // Send complete color settings even when an attribute was already selected.
	FullPut           bool         `od:"od_full_put"`           // Transmit every cell during a block update, including unchanged cells.
	InputBufferSize   uint16       `od:"od_in_buf_size"`        // Input ring entries allocated at startup. Zero selects 256 with 255 usable.
	Inactivity        int16        `od:"od_inactivity"`         // Idle timeout in seconds. Initially 200. Zero disables it.
	InactiveWarning   int16        `od:"od_inactive_warning"`   // Seconds before idle expiry to warn the caller. Initially 10.
	InternalDebug     bool         `od:"od_internal_debug"`     // Diagnostic instrumentation flag. Only diagnostic builds use it.
	MaxKeyLatency     uint32       `od:"od_max_key_latency"`    // Legacy latency field. The current kernel ignores it.
	ListPause         byte         `od:"od_list_pause"`         // Nonzero enables the pause key during file display and listing.
	ListStop          byte         `od:"od_list_stop"`          // Nonzero enables stop keys during file display and listing.
	LogMessages       [14]string   `od:"od_logfile_messages"`   // Templates for the 14 native activity log events.
	NoCopyright       bool         `od:"od_nocopyright"`        // Unused compatibility field.
	NoRACodes         bool         `od:"od_no_ra_codes"`        // Suppress RemoteAccess and QuickBBS substitutions. Initially true.
	PageLen           byte         `od:"od_page_len"`           // Duration in seconds of the audible operator page.
	Copyright         string       `od:"od_prog_copyright"`     // Program copyright text used during startup.
	Program           string       `od:"od_prog_name"`          // Door name used in displays and activity logging.
	Version           string       `od:"od_prog_version"`       // Program version displayed with the door name.
	RegKey            uint32       `od:"od_reg_key"`            // Unused registration key retained for compatibility.
	RegName           string       `od:"od_reg_name"`           // Unused registration name retained for compatibility.
	SilentMode        bool         `od:"od_silent_mode"`        // Current silent mode. Use Config.Silent at startup and Door.SetSilent during the session.
	StatusOn          bool         `od:"od_status_on"`          // Enable local status processing. Set false after startup to disable it.
	SpawnFreezeTime   bool         `od:"od_spawn_freeze_time"`  // Suspend caller time charging for supported waited child launches.
	SwappingDisable   bool         `od:"od_swapping_disable"`   // Legacy DOS option to prevent swapping the door out for a child.
	SwappingNoEMS     bool         `od:"od_swapping_noems"`     // Legacy DOS option to bypass expanded memory for swapping.
	SwappingPath      string       `od:"od_swapping_path"`      // Legacy DOS swap file search path.
	CommandHelp       string       `od:"od_cmd_line_help"`      // Replacement launcher help when no Usage hook is installed.
}

// SessionState groups read-only observations maintained by OpenDoors.
type SessionState struct {
	ChatActive      bool  `od:"od_chat_active"`        // True during native line-oriented operator chat.
	StatusLine      byte  `od:"od_current_statusline"` // Last selected status display. Index 8 means hidden.
	Error           int16 `od:"od_error"`              // Native diagnostic slot. Check the Go operation error for a reliable result.
	LastInput       byte  `od:"od_last_input"`         // Last byte reader source. Zero denotes remote and one local.
	DeductedMinutes int16 `od:"od_maxtime_deduction"`  // Minutes temporarily withheld to apply the door time cap.
	Attribute       int16 `od:"od_cur_attrib"`         // Current IBM attribute or -1 before one has been established.
	ReturnOnExit    bool  `od:"od_noexit"`             // True for Go-managed returning shutdown.
}

// KeyBindings groups local operator key codes. Install custom actions through Setup.HotKeys.
type KeyBindings struct {
	Chat        uint16    `od:"key_chat"`        // Enter or leave operator chat.
	Shell       uint16    `od:"key_dosshell"`    // Enter the local command interpreter.
	DropToBBS   uint16    `od:"key_drop2bbs"`    // End the door and leave the remote connection for the BBS.
	Hangup      uint16    `od:"key_hangup"`      // Disconnect and end the session.
	KeyboardOff uint16    `od:"key_keyboardoff"` // Toggle remote keyboard input.
	LessTime    uint16    `od:"key_lesstime"`    // Subtract one minute from the caller’s balance.
	Lockout     uint16    `od:"key_lockout"`     // Set security to zero and disconnect the caller.
	MoreTime    uint16    `od:"key_moretime"`    // Add one minute to the caller’s balance.
	Status      [9]uint16 `od:"key_status"`      // Keys indexed by status display number, including 8 to hide.
	SysopNext   uint16    `od:"key_sysopnext"`   // Toggle the next-session operator reservation.
	HotKeyCount byte      `od:"od_num_keys"`     // Number of occupied custom key slots, at most 16.
	HotKeys     [16]int16 `od:"od_hot_key"`      // Active operator key codes. Use Setup.HotKeys to install actions.
	LastHotKey  int16     `od:"od_last_hot"`     // Most recently recognized custom key. Convert to uint16 for comparisons.
}

// Prompts groups CP437 messages, response bytes, and native format strings.
type Prompts struct {
	AfterChat         string     `od:"od_after_chat"`         // Text at chat cleanup before AfterChat runs.
	AfterShell        string     `od:"od_after_shell"`        // Text after the local shell returns.
	BeforeChat        string     `od:"od_before_chat"`        // Text displayed after the chat hook accepts entry.
	BeforeShell       string     `od:"od_before_shell"`       // Text before invoking the local shell.
	ChatReason        string     `od:"od_chat_reason"`        // Question asking why the caller wants chat.
	Continue          string     `od:"od_continue"`           // File display and listing page prompt.
	ContinueYes       byte       `od:"od_continue_yes"`       // Response byte requesting another page.
	ContinueNo        byte       `od:"od_continue_no"`        // Response byte stopping the display.
	ContinueNonstop   byte       `od:"od_continue_nonstop"`   // Response byte requesting uninterrupted display.
	Day               [7]string  `od:"od_day"`                // Short weekday names in Sunday-first order.
	HangingUp         string     `od:"od_hanging_up"`         // Local notice while disconnecting.
	Exiting           string     `od:"od_exiting"`            // Local notice when returning to the BBS.
	HelpText          string     `od:"od_help_text"`          // First row of standard personality key help.
	HelpText2         string     `od:"od_help_text2"`         // Second row of standard personality key help.
	InactivityTimeout string     `od:"od_inactivity_timeout"` // Notice when the inactivity limit is reached.
	InactivityWarning string     `od:"od_inactivity_warning"` // Notice before the inactivity limit is reached.
	Month             [12]string `od:"od_month"`              // Short month names in January-first order.
	NoKeyboard        string     `od:"od_no_keyboard"`        // Indicator for disabled caller input.
	NoSysop           string     `od:"od_no_sysop"`           // Message when the operator cannot be paged.
	NoResponse        string     `od:"od_no_response"`        // Message when an operator page expires.
	NoTime            string     `od:"od_no_time"`            // Notice on expiration of the session time balance.
	Offline           string     `od:"od_offline"`            // Marker for an unavailable file in a listing.
	Paging            string     `od:"od_paging"`             // Message while signaling the operator.
	PressKey          string     `od:"od_press_key"`          // Prompt following an unavailable or unanswered page.
	SendingRIP        string     `od:"od_sending_rip"`        // Local prefix for a RIP file sent without local echo.
	StatusLine        [3]string  `od:"od_status_line"`        // Three strings used to construct the standard status display.
	SysopNext         string     `od:"od_sysop_next"`         // Indicator that the operator has the next session.
	TimeLeft          string     `od:"od_time_left"`          // Status template for remaining minutes.
	TimeWarning       string     `od:"od_time_warning"`       // Template for warnings at three, two and one minute remaining.
	WantChat          string     `od:"od_want_chat"`          // Indicator for a pending chat request.
}

// DisplayColors groups IBM attributes for operator and caller displays.
type DisplayColors struct {
	ChatSysop     byte `od:"od_chat_color1"`        // Operator text during chat.
	ChatCaller    byte `od:"od_chat_color2"`        // Caller text during chat.
	ListComment   byte `od:"od_list_comment_col"`   // Description and comment text in file listings.
	ListName      byte `od:"od_list_name_col"`      // Filename in file listings.
	ListOffline   byte `od:"od_list_offline_col"`   // Missing file indicator.
	ListSize      byte `od:"od_list_size_col"`      // File size in listings.
	ListTitle     byte `od:"od_list_title_col"`     // File listing heading.
	LocalWindow   byte `od:"od_local_win_col"`      // Text and borders in local message windows.
	Continue      byte `od:"od_continue_col"`       // Page continuation prompt.
	MenuTitle     byte `od:"od_menu_title_col"`     // Popup title.
	MenuBorder    byte `od:"od_menu_border_col"`    // Popup frame.
	MenuText      byte `od:"od_menu_text_col"`      // Ordinary popup item text.
	MenuKey       byte `od:"od_menu_key_col"`       // Hotkey in an unselected item.
	MenuHighlight byte `od:"od_menu_highlight_col"` // Selected item text.
	MenuHighKey   byte `od:"od_menu_highkey_col"`   // Hotkey in the selected item.
}

// WindowsSettings groups borrowed GUI startup values on Windows.
type WindowsSettings struct {
	AppIcon    uintptr `od:"od_app_icon"` // Borrowed Windows application icon handle for startup.
	ShowWindow int32   `od:"od_cmd_show"` // WinMain show command applied during GUI initialization.
}

// DisableFlags selects optional behavior to turn off.
type DisableFlags uint16

const (
	DisableDropFile DisableFlags = 1 << iota
	DisableCarrierDetection
	DisableTimeout
	DisableLocalOverride
	DisableSpeedSetting
	DisableLocalInput
	DisableSysopKeys
	DisableDTR
	DisableNamePrompt
	DisableSIGHUP      // Unix only. Set in BeforeInit to manage SIGHUP in the application.
	DisableWildcat     // Skip automatic DOOR.SYS companion discovery.
	DisableWriteback   // Leave all primary and companion updates to the door.
	DisableRIPClear    // Keep RIP capabilities but omit the startup clear.
	DisableRemoteStdio // Unix only. Classify the standard streams as local.
	DisableKeepOnEOF   // Unix stdio only. Disconnect after draining input even for local callers.
)

// EOFDisconnect opts Unix stdio into disconnecting after the last buffered key.
// Clear this bit to use the connection default.
const EOFDisconnect DisableFlags = DisableKeepOnEOF

// CommunicationMethod identifies the session transport.
type CommunicationMethod byte

const (
	Fossil CommunicationMethod = iota + 1
	InternalSerial
	WindowsSerial
	Door32
	Socket
	Stdio
)

// DropFormat identifies the launcher record that was loaded.
type DropFormat byte

const (
	DropDORINFO DropFormat = iota
	DropEXITINFO
	DropRA1
	DropChain
	DropSFDoors
	DropCallInfo
	DropGAP
	DropDoorway
	DropQBBS275
	DropCustom
	DropWildcat
	DropRA2
	DropTriBBS
	DropDoor32
	DropBBSDev
	DropDoorDrop
	DropNone DropFormat = 100
)

// PagePolicy determines whether the sysop can be paged.
type PagePolicy byte

const (
	PageDisabled PagePolicy = iota
	PageEnabled
	PageDuringHours
)

// Indices into SessionOptions.ExitLevels.
const (
	ExitEnabled = iota
	ExitCritical
	ExitNoCarrier
	ExitHangup
	ExitTimeout
	ExitInactivity
	ExitDropToBBS
	ExitNormal
)

// Indices into SessionOptions.BoxChars.
const (
	BoxUpperLeft = iota
	BoxTop
	BoxUpperRight
	BoxLeft
	BoxLowerLeft
	BoxLowerRight
	BoxBottom
	BoxRight
)

// Flow control selections for ConnectionSettings.FlowControl.
const (
	DefaultFlow = iota
	RTSCTSFlow
	NoFlow
)

// Values for EventSettings.Status.
const (
	EventDeleted = iota
	EventEnabled
	EventDisabled
)
