# Python binary I/O and services

[Python guide](../../guides/python.md) · [Session and errors](index.md) · [Display and input](terminal.md)

## Raw transfers

| `Door` method | Result |
| --- | --- |
| [`read_raw(size, timeout=None)`](Door-read_raw.md) | Remote `bytes` before key or character translation, up to `size` and at most 64 KiB per call. |
| [`write_raw(data, timeout=None)`](Door-write_raw.md) | Number of source `bytes` accepted or a `SendError`. |
| [`suppress_unsolicited_output()`](Door-suppress_unsolicited_output.md) | Context manager that defers warnings and chat. |

Complete or clear pending text before reading raw bytes. Use `None` to
wait indefinitely, a zero `timedelta` for one attempt or a positive
`timedelta` for a bounded wait. Reads wait for the first byte then drain
available input. Expiry before progress raises `TimeoutError`.

Use `with door.suppress_unsolicited_output():` around an entire protocol
exchange. Enter and exit each scope on the owner thread in nesting order.
An exit attempted from another thread or inside a reservation raises
`OwnershipError` and leaves the scope available for normal owner cleanup.

Inspect `SendError.accepted` and `__cause__`. After timeout retry exactly
`unsent` before other writes. Keep CR LF together. Use `reset_inactivity()`
after meaningful completed protocol activity.

## Telnet

The [`telnet_binary`](Door-telnet_binary.md) property is `None` off Telnet or a
`TelnetStatus(mode, reported)`. `TelnetBinary` values are `NONE`, `RECEIVE`,
`TRANSMIT` and `BOTH`. The launcher fallback describes inherited state and
does no negotiation. Check after reads for a peer STATUS report changing
the effective mode. IAC escaping remains active. See the
[Binary example](../../guides/examples.md#binary).

## Notifications

With `notifications=True`, call [`drain_notifications()`](Door-drain_notifications.md) after native
operations and before leaving the context, including after automatic
shutdown. It returns a list of `Notification(kind, message, dropped)`
in order. The oldest 32 events are retained.

`NotificationKind` includes `CHAT_STARTED`, `CHAT_ENDED`, `DISCONNECTED`,
`SESSION_ENDING`, `TIME_MESSAGE` and `OVERFLOW`. Display intercepted
time and idle warnings from `message` yourself. An overflow reports
the `dropped` count.

## Shared files

[`with_reservation(name, work, timeout=timedelta())`](Door-with_reservation.md) calls `work()` and
returns its result. Use 1–31 printable ASCII bytes for the name and one
`registry` path across nodes. Zero timeout attempts acquisition once.
All local sessions share one reservation identity.

Finish protected work and close files inside the synchronous callable.
A returned coroutine or generator would run after release. Keep door calls
outside the reservation. If the callable and cleanup both fail, the
exception group contains the application error first.

## Log and operator

- [`log(message)`](Door-log.md) appends and flushes one line to `log_file`. Omit control characters.
- [`menu(path, choices)`](Door-menu.md) displays a hotkey menu and returns a single character or `None` if the file cannot open. Use printable ASCII choices.
- [`page_sysop()`](Door-page_sysop.md) prompts for a reason and requests an operator page.
