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

// ConnectionSettings holds the connection fields of Settings.
type ConnectionSettings struct {
	DropFile       string              `od:"info_path"`
	Baud           uint32              `od:"baud"`
	ConnectSpeed   uint32              `od:"od_connect_speed"`
	Address        int16               `od:"od_com_address"`
	IRQ            byte                `od:"od_com_irq"`
	Method         CommunicationMethod `od:"od_com_method"`
	FlowControl    byte                `od:"od_com_flow_control"`
	ReceiveBuffer  uint16              `od:"od_com_rx_buf"`
	TransmitBuffer uint16              `od:"od_com_tx_buf"`
	FIFOTrigger    byte                `od:"od_com_fifo_trigger"`
	NoFIFO         bool                `od:"od_com_no_fifo"`
	NoFossil       bool                `od:"od_no_fossil"`
	UseSocket      bool                `od:"od_use_socket"`
	Port           int16               `od:"port"`
	OpenHandle     uintptr             `od:"od_open_handle"`
	UTF8           bool                `od:"od_cp437_to_utf8_out"`
	InfoType       DropFormat          `od:"od_info_type"`
	ExtendedInfo   byte                `od:"od_extended_info"`
	Node           uint16              `od:"od_node"`
	RAInfo         byte                `od:"od_ra_info"`
}

// SystemSettings holds the system fields of Settings.
type SystemSettings struct {
	Name        string    `od:"system_name"`
	SysopName   string    `od:"sysop_name"`
	Calls       int32     `od:"system_calls"`
	LastCaller  string    `od:"system_last_caller"`
	StartDate   string    `od:"timelog_start_date"`
	BusyPerHour [24]int16 `od:"timelog_busyperhour"`
	BusyPerDay  [7]int16  `od:"timelog_busyperday"`
	SysopNext   byte      `od:"sysop_next"`
	LastHandle  string    `od:"system_last_handle"`
}

// CallerSettings holds the caller fields of Settings.
type CallerSettings struct {
	Name               string     `od:"user_name"`
	Location           string     `od:"user_location"`
	Password           string     `od:"user_password"`
	DataPhone          string     `od:"user_dataphone"`
	HomePhone          string     `od:"user_homephone"`
	LastTime           string     `od:"user_lasttime"`
	LastDate           string     `od:"user_lastdate"`
	Attribute          byte       `od:"user_attribute"`
	Flags              [4]byte    `od:"user_flags"`
	NetCredit          uint32     `od:"user_net_credit"`
	Pending            uint32     `od:"user_pending"`
	Messages           uint16     `od:"user_messages"`
	LastRead           uint32     `od:"user_lastread"`
	Security           uint16     `od:"user_security"`
	Calls              uint32     `od:"user_numcalls"`
	Uploads            uint32     `od:"user_uploads"`
	Downloads          uint32     `od:"user_downloads"`
	UploadKB           uint32     `od:"user_upk"`
	DownloadKB         uint32     `od:"user_downk"`
	TodayKB            uint32     `od:"user_todayk"`
	TimeUsed           uint16     `od:"user_time_used"`
	ScreenLength       uint16     `od:"user_screen_length"`
	LastPasswordChange byte       `od:"user_last_pwdchange"`
	Attrib2            byte       `od:"user_attrib2"`
	Group              uint16     `od:"user_group"`
	NetmailEntered     byte       `od:"user_netmailentered"`
	EchomailEntered    byte       `od:"user_echomailentered"`
	LoginTime          string     `od:"user_logintime"`
	LoginDate          string     `od:"user_logindate"`
	Minutes            int16      `od:"user_timelimit"`
	LoginSeconds       int32      `od:"user_loginsec"`
	Credit             int32      `od:"user_credit"`
	Number             uint16     `od:"user_num"`
	ReadThrough        int16      `od:"user_readthru"`
	Pages              int16      `od:"user_numpages"`
	DownloadLimit      int16      `od:"user_downlimit"`
	CreatedAt          string     `od:"user_timeofcreation"`
	LogonPassword      string     `od:"user_logonpassword"`
	WantsChat          byte       `od:"user_wantchat"`
	ANSI               byte       `od:"user_ansi"`
	DeductedTime       int16      `od:"user_deducted_time"`
	MenuStack          [50]string `od:"user_menustack"`
	MenuDepth          byte       `od:"user_menustackpointer"`
	Alias              string     `od:"user_handle"`
	Comment            string     `od:"user_comment"`
	FirstCall          string     `od:"user_firstcall"`
	CombinedRecord     [200]byte  `od:"user_combinedrecord"`
	Birthday           string     `od:"user_birthday"`
	SubscriptionDate   string     `od:"user_subdate"`
	ScreenWidth        byte       `od:"user_screenwidth"`
	Language           byte       `od:"user_language"`
	DateFormat         byte       `od:"user_date_format"`
	ForwardTo          string     `od:"user_forward_to"`
	ErrorFree          byte       `od:"user_error_free"`
	EMSISession        byte       `od:"user_emsi_session"`
	EMSICRT            string     `od:"user_emsi_crtdef"`
	EMSIProtocols      string     `od:"user_emsi_protocols"`
	EMSICapabilities   string     `od:"user_emsi_capabilities"`
	EMSIRequests       string     `od:"user_emsi_requests"`
	EMSISoftware       string     `od:"user_emsi_software"`
	HoldAttr1          byte       `od:"user_hold_attr1"`
	HoldAttr2          byte       `od:"user_hold_attr2"`
	HoldLen            byte       `od:"user_hold_len"`
	ChatReason         string     `od:"user_reasonforchat"`
	CallSign           string     `od:"user_callsign"`
	MsgArea            uint16     `od:"user_msg_area"`
	FileArea           uint16     `od:"user_file_area"`
	Protocol           byte       `od:"user_protocol"`
	FileGroup          uint16     `od:"user_file_group"`
	LastBirthdayCheck  byte       `od:"user_last_birthday_check"`
	Sex                byte       `od:"user_sex"`
	ExitInfoRecord     uint32     `od:"user_xi_record"`
	MsgGroup           uint16     `od:"user_msg_group"`
	Avatar             byte       `od:"user_avatar"`
	Organization       string     `od:"user_org"`
	Address            [3]string  `od:"user_address"`
	PasswordCRC        int32      `od:"user_pwd_crc"`
	LogonPasswordCRC   int32      `od:"user_logon_pwd_crc"`
	LastCostMenu       string     `od:"user_last_cost_menu"`
	MenuCost           uint16     `od:"user_menu_cost"`
	RIP                byte       `od:"user_rip"`
	RIPVer             byte       `od:"user_rip_ver"`
	Attrib3            byte       `od:"user_attrib3"`
	Expert             bool       `od:"user_expert"`
}

// EventSettings holds the event fields of Settings.
type EventSettings struct {
	Status     byte   `od:"event_status"`
	StartTime  string `od:"event_starttime"`
	ErrorLevel byte   `od:"event_errorlevel"`
	Days       byte   `od:"event_days"`
	Force      byte   `od:"event_force"`
	LastRun    string `od:"event_last_run"`
}

// SessionOptions holds the options fields of Settings.
type SessionOptions struct {
	AlwaysClear       bool         `od:"od_always_clear"`
	ForceLocal        bool         `od:"od_force_local"`
	LogDisabled       bool         `od:"od_logfile_disable"`
	LogFile           string       `od:"od_logfile_name"`
	MaxMinutes        uint16       `od:"od_maxtime"`
	Paging            PagePolicy   `od:"od_okaytopage"`
	PageStartMinute   int16        `od:"od_pagestartmin"`
	PageEndMinute     int16        `od:"od_pageendmin"`
	PagePausing       bool         `od:"od_page_pausing"`
	PageStatusline    int16        `od:"od_page_statusline"`
	UserKeyboardOn    bool         `od:"od_user_keyboard_on"`
	UpdateStatusNow   bool         `od:"od_update_status_now"`
	BoxChars          [8]byte      `od:"od_box_chars"`
	Keywords          [49]string   `od:"od_cfg_text"`
	DropLines         [25]string   `od:"od_cfg_lines"`
	ConfigFile        string       `od:"od_config_filename"`
	ColorChar         byte         `od:"od_color_char"`
	ColorDelimiter    byte         `od:"od_color_delimiter"`
	ColorNames        [12]string   `od:"od_color_names"`
	ClearOnExit       bool         `od:"od_clear_on_exit"`
	DefaultRIPWindow  bool         `od:"od_default_rip_win"`
	Disabled          DisableFlags `od:"od_disable"`
	DisableDTR        string       `od:"od_disable_dtr"`
	DisableInactivity bool         `od:"od_disable_inactivity"`
	EmuSimulateModem  bool         `od:"od_emu_simulate_modem"`
	ExitLevels        [8]byte      `od:"od_errorlevel"`
	FullColor         bool         `od:"od_full_color"`
	FullPut           bool         `od:"od_full_put"`
	InputBufferSize   uint16       `od:"od_in_buf_size"`
	Inactivity        int16        `od:"od_inactivity"`
	InactiveWarning   int16        `od:"od_inactive_warning"`
	InternalDebug     bool         `od:"od_internal_debug"`
	MaxKeyLatency     uint32       `od:"od_max_key_latency"`
	ListPause         byte         `od:"od_list_pause"`
	ListStop          byte         `od:"od_list_stop"`
	LogMessages       [14]string   `od:"od_logfile_messages"`
	NoCopyright       bool         `od:"od_nocopyright"`
	NoRACodes         bool         `od:"od_no_ra_codes"`
	PageLen           byte         `od:"od_page_len"`
	Copyright         string       `od:"od_prog_copyright"`
	Program           string       `od:"od_prog_name"`
	Version           string       `od:"od_prog_version"`
	RegKey            uint32       `od:"od_reg_key"`
	RegName           string       `od:"od_reg_name"`
	SilentMode        bool         `od:"od_silent_mode"`
	StatusOn          bool         `od:"od_status_on"`
	SpawnFreezeTime   bool         `od:"od_spawn_freeze_time"`
	SwappingDisable   bool         `od:"od_swapping_disable"`
	SwappingNoEMS     bool         `od:"od_swapping_noems"`
	SwappingPath      string       `od:"od_swapping_path"`
	CommandHelp       string       `od:"od_cmd_line_help"`
}

// SessionState holds the state fields of Settings.
type SessionState struct {
	ChatActive      bool  `od:"od_chat_active"`
	StatusLine      byte  `od:"od_current_statusline"`
	Error           int16 `od:"od_error"`
	LastInput       byte  `od:"od_last_input"`
	DeductedMinutes int16 `od:"od_maxtime_deduction"`
	Attribute       int16 `od:"od_cur_attrib"`
	ReturnOnExit    bool  `od:"od_noexit"`
}

// KeyBindings holds the keys fields of Settings.
type KeyBindings struct {
	Chat        uint16    `od:"key_chat"`
	Shell       uint16    `od:"key_dosshell"`
	DropToBBS   uint16    `od:"key_drop2bbs"`
	Hangup      uint16    `od:"key_hangup"`
	KeyboardOff uint16    `od:"key_keyboardoff"`
	LessTime    uint16    `od:"key_lesstime"`
	Lockout     uint16    `od:"key_lockout"`
	MoreTime    uint16    `od:"key_moretime"`
	Status      [9]uint16 `od:"key_status"`
	SysopNext   uint16    `od:"key_sysopnext"`
	HotKeyCount byte      `od:"od_num_keys"`
	HotKeys     [16]int16 `od:"od_hot_key"`
	LastHotKey  int16     `od:"od_last_hot"`
}

// Prompts holds the prompts fields of Settings.
type Prompts struct {
	AfterChat         string     `od:"od_after_chat"`
	AfterShell        string     `od:"od_after_shell"`
	BeforeChat        string     `od:"od_before_chat"`
	BeforeShell       string     `od:"od_before_shell"`
	ChatReason        string     `od:"od_chat_reason"`
	Continue          string     `od:"od_continue"`
	ContinueYes       byte       `od:"od_continue_yes"`
	ContinueNo        byte       `od:"od_continue_no"`
	ContinueNonstop   byte       `od:"od_continue_nonstop"`
	Day               [7]string  `od:"od_day"`
	HangingUp         string     `od:"od_hanging_up"`
	Exiting           string     `od:"od_exiting"`
	HelpText          string     `od:"od_help_text"`
	HelpText2         string     `od:"od_help_text2"`
	InactivityTimeout string     `od:"od_inactivity_timeout"`
	InactivityWarning string     `od:"od_inactivity_warning"`
	Month             [12]string `od:"od_month"`
	NoKeyboard        string     `od:"od_no_keyboard"`
	NoSysop           string     `od:"od_no_sysop"`
	NoResponse        string     `od:"od_no_response"`
	NoTime            string     `od:"od_no_time"`
	Offline           string     `od:"od_offline"`
	Paging            string     `od:"od_paging"`
	PressKey          string     `od:"od_press_key"`
	SendingRIP        string     `od:"od_sending_rip"`
	StatusLine        [3]string  `od:"od_status_line"`
	SysopNext         string     `od:"od_sysop_next"`
	TimeLeft          string     `od:"od_time_left"`
	TimeWarning       string     `od:"od_time_warning"`
	WantChat          string     `od:"od_want_chat"`
}

// DisplayColors holds the colors fields of Settings.
type DisplayColors struct {
	ChatSysop     byte `od:"od_chat_color1"`
	ChatCaller    byte `od:"od_chat_color2"`
	ListComment   byte `od:"od_list_comment_col"`
	ListName      byte `od:"od_list_name_col"`
	ListOffline   byte `od:"od_list_offline_col"`
	ListSize      byte `od:"od_list_size_col"`
	ListTitle     byte `od:"od_list_title_col"`
	LocalWindow   byte `od:"od_local_win_col"`
	Continue      byte `od:"od_continue_col"`
	MenuTitle     byte `od:"od_menu_title_col"`
	MenuBorder    byte `od:"od_menu_border_col"`
	MenuText      byte `od:"od_menu_text_col"`
	MenuKey       byte `od:"od_menu_key_col"`
	MenuHighlight byte `od:"od_menu_highlight_col"`
	MenuHighKey   byte `od:"od_menu_highkey_col"`
}

// WindowsSettings holds the windows fields of Settings.
type WindowsSettings struct {
	AppIcon    uintptr `od:"od_app_icon"`
	ShowWindow int32   `od:"od_cmd_show"`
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
)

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
