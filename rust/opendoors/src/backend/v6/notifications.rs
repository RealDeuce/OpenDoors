use super::{text, Session};
use crate::Notification;
use std::{
    ffi::c_char,
    sync::{
        atomic::{AtomicBool, AtomicUsize, Ordering},
        Mutex,
    },
};

#[derive(Clone, Copy)]
enum Record {
    Start,
    End,
    Exit,
    Lost,
    Message([u8; 160]),
}

// The V6 API has no callback context. A single process-lifetime queue
// is valid because the session claim can never be reused. No user closure,
// allocation, blocking lock or reference into the session crosses the ABI.
static ENABLED: AtomicBool = AtomicBool::new(false);
static DROPPED: AtomicUsize = AtomicUsize::new(0);
static QUEUE: Mutex<[Option<Record>; 32]> = Mutex::new([None; 32]);

fn record(item: Record) {
    if !ENABLED.load(Ordering::Acquire) {
        return;
    }
    if let Ok(mut slots) = QUEUE.try_lock() {
        if let Some(slot) = slots.iter_mut().find(|s| s.is_none()) {
            *slot = Some(item);
            return;
        }
    }
    DROPPED.fetch_add(1, Ordering::Relaxed);
}

pub(super) fn enable() {
    ENABLED.store(true, Ordering::Release)
}
pub(super) fn ending() {
    record(Record::Exit)
}
pub(super) fn disconnected() {
    record(Record::Lost)
}
pub(super) unsafe extern "C" fn start() {
    record(Record::Start)
}
pub(super) unsafe extern "C" fn end() {
    record(Record::End)
}
pub(super) unsafe extern "C" fn time(mut ptr: *mut c_char) {
    if ptr.is_null() {
        return;
    }
    let mut bytes = [0; 160];
    for slot in &mut bytes {
        // SAFETY: V6 supplies a terminated string valid for this callback.
        // Copy only through its first NUL, without retaining the pointer.
        unsafe {
            if *ptr == 0 {
                break;
            }
            *slot = *ptr as u8;
            ptr = ptr.add(1);
        }
    }
    record(Record::Message(bytes))
}

impl Session {
    pub(crate) fn drain(&mut self) -> Vec<Notification> {
        let batch = {
            let mut slots = QUEUE.lock().unwrap_or_else(|e| e.into_inner());
            std::mem::take(&mut *slots)
        };
        let lost = DROPPED.swap(0, Ordering::Relaxed);
        let mut events: Vec<_> = batch
            .into_iter()
            .flatten()
            .map(|r| match r {
                Record::Start => Notification::ChatStarted,
                Record::End => Notification::ChatEnded,
                Record::Exit => Notification::SessionEnding,
                Record::Lost => Notification::Disconnected,
                Record::Message(bytes) => Notification::TimeMessage(
                    bytes
                        .into_iter()
                        .take_while(|b| *b != 0)
                        .map(text::character)
                        .collect(),
                ),
            })
            .collect();
        if lost != 0 {
            events.push(Notification::Overflow(lost))
        }
        events
    }
}
