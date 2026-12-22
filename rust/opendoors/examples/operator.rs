//! Run with --local, or launch from a BBS with an inherited drop file.
use opendoors::{Door, Hooks, PersonalityContext, PersonalityEvent, Result};
use std::{cell::Cell, rc::Rc};

fn main() -> Result<()> {
    let ticks = Rc::new(Cell::new(0u64));
    let count = ticks.clone();
    let mut builder = Door::builder().parse_args()?.hooks(Hooks {
        kernel: Some(Box::new(move || count.set(count.get().saturating_add(1)))),
        ..Default::default()
    });
    if PersonalityContext::has_console_helpers() {
        builder = builder.add_personality("Ticks", 0..=22, move |event, panel| {
            if matches!(
                event,
                PersonalityEvent::Display(_) | PersonalityEvent::Update(_)
            ) {
                panel.set_cursor(23, 0)?;
                panel.set_attribute(0x1f)?;
                panel.print(format_args!("Status panel   Kernel passes {}", ticks.get()))?;
            }
            Ok(())
        });
    }
    builder.run(|door| {
        if PersonalityContext::has_console_helpers() {
            door.set_personality("Ticks")?;
            door.force_status_update()?;
        }
        door.poll()?;
        door.check_callbacks()?;
        door.println("Operator callbacks ready")
    })
}
