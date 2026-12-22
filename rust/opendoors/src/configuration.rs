use crate::{Door, DoorBuilder, Result};
use std::{fmt, path::PathBuf, rc::Rc};

/// Optional V6 configuration component. Disabled until [DoorBuilder::config_file].
#[derive(Debug, Default, Clone, PartialEq, Eq)]
pub enum ConfigFile {
    /// Try door.cfg in the working directory. Missing is allowed.
    #[default]
    Default,
    /// Try the supplied path, then its basename. V6 exits if both fail.
    Required(PathBuf),
}

macro_rules! vocabulary {
    ($name:ident,$doc:literal, $($variant:ident => $word:literal, $meaning:literal,)+) => {
        #[doc=$doc]
        #[derive(Debug,Clone,Copy,PartialEq,Eq,Hash)]
        pub enum $name {
            $(
                #[doc = concat!($meaning, " Default spelling is `", $word, "`.")]
                $variant,
            )+
        }
        impl $name {
            /// All entries in native order.
            pub const ALL:[Self;[ $(stringify!($variant)),+ ].len()]=[$(Self::$variant,)+];
            /// Original spelling before customization and uppercasing.
            pub const fn default_name(self)->&'static str{
                match self { $(Self::$variant=>$word,)+ }
            }
        }
    };
}
vocabulary!(ConfigKeyword,"A built-in configuration keyword.",
    Node=>"Node", "Set the node number.",
    BbsDir=>"BBSDir", "Set the drop-file search path.",
    DoorDir=>"DoorDir", "Change the working directory for the door.",
    LogFileName=>"LogFileName", "Select the activity log path.",
    DisableLogging=>"DisableLogging", "Disable native activity logging.",
    SundayPagingHours=>"SundayPagingHours", "Set the Sunday paging interval.",
    MondayPagingHours=>"MondayPagingHours", "Set the Monday paging interval.",
    TuesdayPagingHours=>"TuesdayPagingHours", "Set the Tuesday paging interval.",
    WednesdayPagingHours=>"WednesdayPagingHours", "Set the Wednesday paging interval.",
    ThursdayPagingHours=>"ThursdayPagingHours", "Set the Thursday paging interval.",
    FridayPagingHours=>"FridayPagingHours", "Set the Friday paging interval.",
    SaturdayPagingHours=>"SaturdayPagingHours", "Set the Saturday paging interval.",
    MaximumDoorTime=>"MaximumDoorTime", "Cap the door time in minutes.",
    SysopName=>"SysopName", "Override the operator name.",
    SystemName=>"SystemName", "Override the BBS name.",
    SwappingDisable=>"SwappingDisable", "Disable legacy process swapping.",
    SwappingDir=>"SwappingDir", "Set the legacy swap directory.",
    SwappingNoEms=>"SwappingNoEMS", "Exclude expanded memory from legacy swapping.",
    LockedBps=>"LockedBPS", "Override the line rate in bits per second.",
    SerialPort=>"SerialPort", "Override the serial port number.",
    CustomFileName=>"CustomFileName", "Select a custom drop file to read.",
    CustomFileLine=>"CustomFileLine", "Map the next record line using [CustomLine].",
    InactivityTimeout=>"InactivityTimeout", "Set the idle timeout in seconds.",
    PageDuration=>"PageDuration", "Set the paging duration in seconds.",
    ChatUserColor=>"ChatUserColour", "Choose the caller chat attribute.",
    ChatSysopColor=>"ChatSysopColour", "Choose the operator chat attribute.",
    FileListTitleColor=>"FileListTitleColour", "Set the listing heading attribute.",
    FileListNameColor=>"FileListNameColour", "Set the filename attribute.",
    FileListSizeColor=>"FileListSizeColour", "Set the file size attribute.",
    FileListDescriptionColor=>"FileListDescriptionColour", "Set the file description attribute.",
    FileListOfflineColor=>"FileListOfflineColour", "Set the offline file attribute.",
    Personality=>"Personality", "Select an operator display personality.",
    NoFossil=>"NoFossil", "Disable legacy FOSSIL driver detection.",
    PortAddress=>"PortAddress", "Set the UART base address in hexadecimal.",
    PortIrq=>"PortIRQ", "Set the UART interrupt request number.",
    ReceiveBuffer=>"ReceiveBuffer", "Set the input buffer size in bytes.",
    TransmitBuffer=>"TransmitBuffer", "Set the output buffer size in bytes.",
    PagePromptColor=>"PagePromptColour", "Set the listing continuation prompt attribute.",
    LocalMode=>"LocalMode", "Force a local session.",
    PopupMenuTitleColor=>"PopupMenuTitleColour", "Set the popup title attribute.",
    PopupMenuBorderColor=>"PopupMenuBorderColour", "Set the popup frame attribute.",
    PopupMenuTextColor=>"PopupMenuTextColour", "Set the popup item attribute.",
    PopupMenuKeyColor=>"PopupMenuKeyColour", "Set the popup shortcut attribute.",
    PopupMenuHighlightColor=>"PopupMenuHighlightColour", "Set the selected item attribute.",
    PopupMenuHighKeyColor=>"PopupMenuHighKeyColour", "Set the selected shortcut attribute.",
    NoFifo=>"NoFIFO", "Disable legacy UART FIFO buffering.",
    FifoTriggerSize=>"FIFOTriggerSize", "Choose the receive FIFO threshold.",
    DisableDtr=>"DisableDTR", "Replace the modem command used to drop DTR.",
    NoDtrDisable=>"NoDTRDisable", "Disable the modem DTR script.",
);
vocabulary!(CustomLine,"A CustomFileLine field in a custom drop file.",
    Ignore=>"Ignore", "Skip one input line.",
    ComPort=>"ComPort", "Read a one-based serial port number.",
    FossilPort=>"FossilPort", "Read a zero-based FOSSIL port number.",
    ModemBps=>"ModemBPS", "Read the connection rate in bits per second.",
    LocalMode=>"LocalMode", "Apply the native local-mode flag for this platform.",
    UserName=>"UserName", "Read the complete caller name.",
    UserFirstName=>"UserFirstName", "Start the caller name with the given name.",
    UserLastName=>"UserLastName", "Append a surname to the caller name.",
    Alias=>"Alias", "Read the caller alias.",
    HoursLeft=>"HoursLeft", "Add remaining hours to the session balance.",
    MinutesLeft=>"MinutesLeft", "Add remaining minutes to the session balance.",
    SecondsLeft=>"SecondsLeft", "Add remaining seconds, truncated to whole minutes.",
    Ansi=>"ANSI", "Read the ANSI capability flag.",
    Avatar=>"AVATAR", "Read the AVATAR capability flag.",
    PagePausing=>"PagePausing", "Read the pause-at-page-boundaries preference.",
    ScreenLength=>"ScreenLength", "Read the terminal height in rows.",
    ScreenClearing=>"ScreenClearing", "Read the screen-clearing preference.",
    Security=>"Security", "Read the caller access level.",
    City=>"City", "Read the caller location.",
    Node=>"Node", "Read the BBS node number.",
    SysopName=>"SysopName", "Read the full operator name.",
    SysopFirstName=>"SysopFirstName", "Start the operator name with the given name.",
    SysopLastName=>"SysopLastName", "Append a surname to the operator name.",
    SystemName=>"SystemName", "Read the BBS name.",
    Rip=>"RIP", "Read the RIP capability flag.",
);

pub(crate) type Handler = Rc<dyn Fn(&str, &str)>;

#[derive(Default)]
pub(crate) struct Configuration {
    pub file: Option<ConfigFile>,
    pub keywords: Vec<(ConfigKeyword, String)>,
    pub lines: Vec<(CustomLine, String)>,
    pub callback: Option<Handler>,
}
impl fmt::Debug for Configuration {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("Configuration")
            .field("file", &self.file)
            .field("keywords", &self.keywords)
            .field("lines", &self.lines)
            .finish_non_exhaustive()
    }
}

impl DoorBuilder {
    /// Enable the native configuration component for a trusted file.
    /// Its settings may override earlier startup options.
    pub fn config_file(mut self, file: ConfigFile) -> Self {
        self.configuration.file = Some(file);
        self
    }

    /// Replace a configuration keyword. Empty restores the native spelling.
    pub fn config_keyword(mut self, key: ConfigKeyword, word: impl Into<String>) -> Self {
        self.configuration.keywords.push((key, word.into()));
        self
    }

    /// Replace a field name recognized by CustomFileLine.
    pub fn custom_line(mut self, line: CustomLine, word: impl Into<String>) -> Self {
        self.configuration.lines.push((line, word.into()));
        self
    }

    /// Observe nonblank lines after native processing on the startup thread.
    /// Receives a normalized keyword and trimmed option text in CP437.
    /// Enable [Self::config_file] separately.
    pub fn on_config_line(mut self, handler: impl Fn(&str, &str) + 'static) -> Self {
        self.configuration.callback = Some(Rc::new(handler));
        self
    }
}

impl Door {
    /// Selected configuration filename, including the optional default.
    pub fn config_file(&mut self) -> Result<Option<PathBuf>> {
        self.session.config_file()
    }
    /// Effective configuration spelling after native startup.
    pub fn config_keyword(&mut self, key: ConfigKeyword) -> Result<String> {
        self.session.config_keyword(key)
    }
    /// Effective custom drop-file field name after native startup.
    pub fn custom_line(&mut self, line: CustomLine) -> Result<String> {
        self.session.custom_line(line)
    }
}
