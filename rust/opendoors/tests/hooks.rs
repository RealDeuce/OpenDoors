mod support;

use opendoors::{
    ChatDecision, CustomLogin, Door, Error, Hooks, Inactivity, MissingFile, Notification,
    OperatorKey, Result,
};
use std::{
    sync::{Arc, Mutex},
    time::Duration,
};
use support::{success, Fixture};

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent();
    let events = Arc::new(Mutex::new(Vec::new()));
    let record = |event| {
        let list = events.clone();
        move || list.lock().unwrap().push(event)
    };
    match case.as_str() {
        "end-chat" => {
            let slot = std::rc::Rc::new(std::cell::OnceCell::<opendoors::ChatControl>::new());
            let chat = slot.clone();
            let mut door = builder
                .local()
                .hooks(Hooks {
                    kernel: Some(Box::new(move || {
                        if let Some(control) = chat.get() {
                            if control.is_active() {
                                control.end();
                            }
                        }
                    })),
                    ..Hooks::default()
                })
                .init()?;
            let control = door.chat_control();
            assert!(!control.is_active());
            assert!(slot.set(control.clone()).is_ok());
            door.chat()?;
            door.check_callbacks()?;
            assert!(!door.chat_active()?);
            door.finish()?;
            control.end();
            assert!(!control.is_active());
        }
        "lifecycle" => {
            let before = record("start");
            let local = record("key");
            let time = record("time");
            let mut d = builder
                .local()
                .notifications()
                .hooks(Hooks {
                    kernel: Some(Box::new(record("poll"))),
                    before_chat: Some(Box::new(move || {
                        before();
                        ChatDecision::Cancel
                    })),
                    after_chat: Some(Box::new(record("stop"))),
                    before_exit: Some(Box::new(record("exit"))),
                    before_shell: Some(Box::new(record("shell"))),
                    after_shell: Some(Box::new(record("back"))),
                    configure: Some(Box::new(record("config"))),
                    help: Some(Box::new(record("help"))),
                    local_input: Some(Box::new(move |k| {
                        assert_eq!(k, OperatorKey::new(0x80, 65));
                        local()
                    })),
                    time_message: Some(Box::new(move |s| {
                        assert!(s.contains("Inactivity"));
                        time()
                    })),
                    ..Hooks::default()
                })
                .inactivity(Inactivity::new(
                    Duration::from_secs(5),
                    Duration::from_secs(5),
                ))
                .init()?;
            d.poll()?;
            d.chat()?;
            assert!(!d.chat_active()?);
            assert!(d
                .drain_notifications()
                .starts_with(&[Notification::ChatStarted, Notification::ChatEnded]));
            // SAFETY: Invoke installed entry points for operator events absent
            // on headless hosts. No native pointer escapes this idle session.
            unsafe {
                let ptr = opendoors_sys::od_control_get();
                (*ptr).od_cbefore_shell.unwrap()();
                (*ptr).od_cafter_shell.unwrap()();
                (*ptr).od_config_callback.unwrap()();
                (*ptr).od_help_callback.unwrap()();
                (*ptr).od_local_input.unwrap()(0x8041u16 as i16);
            }
            d.reset_inactivity()?;
            d.read_event_timeout(Duration::from_secs(2))?;
            d.check_callbacks()?;
            d.finish()?;
            assert_eq!(Arc::strong_count(&events), 1);
            let events = events.lock().unwrap();
            assert!(events.contains(&"poll"));
            let rest: Vec<_> = events.iter().copied().filter(|s| *s != "poll").collect();
            assert_eq!(
                rest,
                ["start", "stop", "shell", "back", "config", "help", "key", "time", "exit"]
            );
        }
        "single" => {
            let count = std::rc::Rc::new(std::cell::Cell::new(0));
            let ticks = count.clone();
            let mut door = builder
                .local()
                .hooks(Hooks {
                    kernel: Some(Box::new(move || ticks.set(ticks.get() + 1))),
                    ..Default::default()
                })
                .init()?;
            door.poll()?;
            assert!(count.get() > 0);
            let hot = count.clone();
            door.bind_key(OperatorKey::new(0x93, 0), move || hot.set(5))?;
            door.finish()?;
            assert_eq!(std::rc::Rc::strong_count(&count), 1);
        }
        "keys" => {
            let mut d = builder.local().init()?;
            let mut keys = d.operator_keys()?;
            keys.chat = OperatorKey::new(0x41, 0);
            keys.status[8] = OperatorKey::new(0x81, 27);
            keys.hangup = OperatorKey::DISABLED;
            d.set_operator_keys(keys)?;
            assert_eq!(d.operator_keys()?, keys);
            assert_eq!(d.last_hotkey()?, None);
            let a = OperatorKey::new(0x93, 0);
            let b = OperatorKey::new(0x94, 0);
            let start = d.hotkeys()?;
            d.bind_key(a, record("a"))?;
            d.bind_key(b, record("b"))?;
            assert!(d.bind_key(a, || {}).is_err());
            assert!(d.bind_key(OperatorKey::DISABLED, || {}).is_err());
            assert!(d.unbind_key(a)?);
            assert!(!d.unbind_key(a)?);
            assert_eq!(d.hotkeys()?.last(), Some(&b));
            // SAFETY: Reproduce native dispatch after compacting the table.
            unsafe {
                let ptr = opendoors_sys::od_control_get();
                let i = start.len();
                (*ptr).od_last_hot = (*ptr).od_hot_key[i];
                (*ptr).od_hot_function[i].unwrap()();
            }
            assert_eq!(d.last_hotkey()?, Some(b));
            assert_eq!(*events.lock().unwrap(), ["b"]);
            assert!(d.unbind_key(b)?);
            assert_eq!(d.hotkeys()?, start);
            for scan in 1..=(16 - start.len()) {
                d.bind_key(OperatorKey::new(scan as u8, 0), || {})?;
            }
            assert!(d.bind_key(b, || {}).is_err());
            d.finish()?;
        }
        "local" | "custom" => {
            let custom = case == "custom";
            let mut d = builder
                .drop_file("absent")
                .hooks(Hooks {
                    missing_file: Some(Box::new(move || {
                        if custom {
                            MissingFile::Custom(CustomLogin {
                                name: "René".into(),
                                location: "A".into(),
                                security: 42,
                                minutes: 17,
                                ..Default::default()
                            })
                        } else {
                            MissingFile::Local
                        }
                    })),
                    ..Default::default()
                })
                .init()?;
            if custom {
                let user = d.user()?;
                assert_eq!(user.name, "René");
                assert_eq!(user.security, 42);
            }
            d.finish()?;
        }
        "panic" => {
            let mut d = builder
                .local()
                .hooks(Hooks {
                    before_chat: Some(Box::new(|| panic!("cancel on panic"))),
                    ..Default::default()
                })
                .init()?;
            d.chat()?;
            assert!(matches!(d.check_callbacks(), Err(Error::CallbackPanicked)));
            d.check_callbacks()?;
            d.finish()?;
        }
        _ => unreachable!(),
    }
    println!("completed");
    Ok(())
}

#[test]
fn callback_contract() {
    for case in [
        "keys",
        "end-chat",
        "lifecycle",
        "local",
        "custom",
        "panic",
        "single",
    ] {
        success(&mut Fixture::new(case).command(case));
    }
}
