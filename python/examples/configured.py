"""Read an application setting through the native configuration parser."""
from opendoors import Door

settings: dict[str, str] = {}
with Door.from_args(config_file=True, on_config_line=settings.__setitem__) as door:
    greeting = settings.get("GREETING", "Hello")
    door.println(f"{greeting}, {door.user.name}!")
