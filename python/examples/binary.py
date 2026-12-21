"""One ODBIN1 exchange with a protocol client, never an interactive terminal."""
from datetime import timedelta
from time import monotonic

from opendoors import Door, SendError, TelnetBinary


def exchange(door: Door) -> None:
    deadline = monotonic() + 10

    def budget() -> timedelta:
        status = door.telnet_binary
        if status and status.mode != TelnetBinary.BOTH:
            raise ValueError("requires bidirectional Telnet BINARY")
        left = deadline - monotonic()
        if left <= 0:
            raise TimeoutError("exchange timed out")
        return timedelta(seconds=left)

    def receive(length: int) -> bytes:
        data = bytearray()
        while len(data) < length:
            data.extend(door.read_raw(length - len(data), budget()))
        return bytes(data)

    with door.suppress_unsolicited_output():
        door.write_raw(b"ODBIN1", budget())
        header = receive(2)
        length = int.from_bytes(header, "big")
        if length > 4096:
            raise ValueError("invalid frame length")
        pending = header + receive(length)
        door.reset_inactivity()
        while pending:
            try:
                door.write_raw(pending, min(budget(), timedelta(milliseconds=250)))
                break
            except SendError as exc:
                if not isinstance(exc.__cause__, TimeoutError):
                    raise
                pending = exc.unsent


if __name__ == "__main__":
    with Door.from_args(name="Binary", version="1.0") as door:
        exchange(door)
