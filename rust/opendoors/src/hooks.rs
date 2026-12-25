use crate::{Door, DoorBuilder, Graphics, Result};

/// An IBM operator keystroke. Extended keys usually have ASCII zero.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq, Hash)]
pub struct OperatorKey {
    /// IBM keyboard scan code for the physical key.
    pub scan: u8,
    /// Character byte, usually zero for an extended key.
    pub ascii: u8,
}
impl OperatorKey {
    /// Leave a built-in command unassigned.
    pub const DISABLED: Self = Self::new(0, 0);

    /// Construct a binding from the scan code followed by the character byte.
    pub const fn new(scan: u8, ascii: u8) -> Self {
        Self { scan, ascii }
    }
}

/// The current built-in mappings. Personalities can change them at startup
/// or on selection. Built-in commands take priority over application keys.
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub struct OperatorKeys {
    /// Start or end operator chat.
    pub chat: OperatorKey,
    /// Open the operator shell.
    pub shell: OperatorKey,
    /// End the session and return control to the BBS.
    pub return_to_bbs: OperatorKey,
    /// Disconnect the caller and end the session.
    pub hangup: OperatorKey,
    /// Toggle input from the caller's keyboard.
    pub keyboard_toggle: OperatorKey,
    /// Reduce the caller's time balance.
    pub less_time: OperatorKey,
    /// Invoke the operator lockout command.
    pub lockout: OperatorKey,
    /// Increase the caller's time balance.
    pub more_time: OperatorKey,
    /// Normal, seven alternate displays and hidden.
    pub status: [OperatorKey; 9],
    /// Request that the BBS give the next session to the operator.
    pub sysop_next: OperatorKey,
}

/// Decision returned by the before-chat callback.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum ChatDecision {
    /// Enter the native chat loop.
    Enter,
    /// Skip the input loop. The after-chat callback still runs.
    Cancel,
}

/// Startup data from an application-defined drop file. Rates and ports
/// can be configured on [DoorBuilder]. Zero baud means local operation.
#[derive(Default, Clone, Debug, Eq, PartialEq)]
pub struct CustomLogin {
    /// Caller name supplied to the session.
    pub name: String,
    /// Caller location for the status display.
    pub location: String,
    /// BBS access level for this caller.
    pub security: u16,
    /// Initial session time in whole minutes.
    pub minutes: u16,
    /// Graphics capabilities reported for the terminal.
    pub graphics: Graphics,
    /// Connection speed in bits per second. Zero requests local mode.
    pub baud: u32,
}

/// Startup action when the native reader finds no usable drop file.
#[derive(Clone, Debug, Eq, PartialEq)]
pub enum MissingFile {
    /// Continue normal startup, including fatal failure if data is insufficient.
    Continue,
    /// Use the native local login path.
    Local,
    /// Supply an application-defined login without native drop-file rewrite.
    Custom(CustomLogin),
}

/// An application callback retained until session cleanup.
pub type Hook<T = ()> = Box<dyn Fn() -> T + 'static>;

/// GUI callback invoked by the Windows frame thread.
pub type FrameHook = Box<dyn Fn() + Send + Sync + 'static>;

/// Time and inactivity message handler.
pub type TimeMessageHook = Box<dyn Fn(&str)>;

/// Select synchronous callbacks. Unset fields preserve the native defaults.
/// Keep handlers short and send work to the application via a channel.
/// Help and configuration run on the Windows frame thread. A callback must
/// never reenter OpenDoors. See [Door::check_callbacks] for panic handling.
#[derive(Default)]
pub struct Hooks {
    /// Run as native shutdown begins. Read [crate::exit_info] without reentering the session.
    pub before_exit: Option<Hook>,
    /// Decide whether to enter the chat loop.
    pub before_chat: Option<Hook<ChatDecision>>,
    /// Run after chat, including a cancelled entry.
    pub after_chat: Option<Hook>,
    /// Run before entering the operator shell.
    pub before_shell: Option<Hook>,
    /// Run when control returns from the shell.
    pub after_shell: Option<Hook>,
    /// Run during kernel processing. Avoid blocking the session.
    pub kernel: Option<Hook>,
    /// Handle the Windows frame's Help menu command.
    pub help: Option<FrameHook>,
    /// Handle the Windows frame's configuration command.
    pub configure: Option<FrameHook>,
    /// Choose how to proceed when startup cannot find a drop file.
    pub missing_file: Option<Hook<MissingFile>>,
    /// Observe unconsumed operator input before ordinary queue delivery.
    pub local_input: Option<Box<dyn Fn(OperatorKey)>>,
    /// Replace normal display of time and inactivity messages. The
    /// argument is borrowed for this callback and includes native formatting.
    pub time_message: Option<TimeMessageHook>,
}

impl std::fmt::Debug for Hooks {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.debug_struct("Hooks").finish_non_exhaustive()
    }
}

impl DoorBuilder {
    /// Install owned application callbacks, replacing any earlier selection.
    pub fn hooks(mut self, hooks: Hooks) -> Self {
        self.hooks = hooks;
        self
    }
}

impl Door {
    /// Take the first pending callback failure. Panics are caught inside
    /// each callback in unwinding builds. Shutdown reports unconsumed errors.
    pub fn check_callbacks(&mut self) -> Result<()> {
        self.session.check_callbacks()
    }

    /// Read the current built-in operator mappings.
    pub fn operator_keys(&mut self) -> Result<OperatorKeys> {
        self.session.operator_keys()
    }
    /// Replace the built-in operator mappings.
    pub fn set_operator_keys(&mut self, keys: OperatorKeys) -> Result<()> {
        self.session.set_operator_keys(keys)
    }
    /// All active additional keys, including those owned by personalities.
    pub fn hotkeys(&mut self) -> Result<Vec<OperatorKey>> {
        self.session.hotkeys()
    }
    /// The last custom key reported by V6, unless cleared by the personality.
    pub fn last_hotkey(&mut self) -> Result<Option<OperatorKey>> {
        self.session.last_hotkey()
    }

    /// Register an additional local operator key until unbound or shutdown.
    /// The sixteen native slots are shared with the active personality.
    pub fn bind_key(&mut self, key: OperatorKey, handler: impl Fn() + 'static) -> Result<()> {
        self.session.bind_key(key, std::rc::Rc::new(handler))
    }
    /// Remove an application binding. Returns false for absent or personality keys.
    pub fn unbind_key(&mut self, key: OperatorKey) -> Result<bool> {
        self.session.unbind_key(key)
    }
}

/// Cloneable, owner-thread access to the chat stop flag. May be used
/// inside a synchronous application callback without reentering V6.
#[derive(Clone)]
pub struct ChatControl(crate::backend::ChatFlag);

impl Door {
    /// Obtain a stop handle for use by a kernel or operator callback.
    pub fn chat_control(&self) -> ChatControl {
        ChatControl(self.session.chat_flag())
    }
}

impl ChatControl {
    /// True during an active chat loop. False after shutdown.
    pub fn is_active(&self) -> bool {
        self.0.active()
    }
    /// Ask the current chat loop to return. Harmless after shutdown.
    pub fn end(&self) {
        self.0.end()
    }
}
