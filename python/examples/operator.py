"""Count kernel calls and draw a status panel on supported Windows consoles."""
from opendoors import (
    ConsolePersonality, Door, OperatorKey, PersonalityContext, PersonalityEvent, StatusLine,
)

ticks = 0


def count() -> None:
    global ticks
    ticks += 1


def draw(event: PersonalityEvent, value: StatusLine | OperatorKey | None,
         panel: PersonalityContext) -> None:
    if event in (PersonalityEvent.DISPLAY, PersonalityEvent.UPDATE):
        panel.set_cursor(23, 0)
        panel.set_attribute(0x1F)
        panel.print(f"Status panel   Kernel passes {ticks}")


panels = [ConsolePersonality("Ticks", draw)] if PersonalityContext.has_console_helpers() else []
with Door.from_args(kernel=count, personalities=panels) as door:
    if panels:
        door.set_personality("Ticks")
        door.force_status_update()
    door.poll()
    door.check_callbacks()
    door.println("Operator callbacks ready")
