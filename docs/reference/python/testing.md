# Scripted callers

Use `opendoors.testing` from the Python package to drive an executable
written in any of the five languages. Choose a BBSDEV, DOORDROP, GAP or Wildcat socket launch or
a type-2 DOOR32 Telnet caller. The test process never opens its own door session.

## DOORDROP and orderly EOF

```python
from opendoors.testing import Reply, run_door

result = run_door([executable], [(b"ready", Reply(b"xq", half_close=True))],
                  drop_format="doordrop", user_id="shop-42", user_number=42)
assert result.returncode == 0
assert b"saved" in result.transcript
```

This example assumes a door that reads two keys after printing `ready`
and confirms the save. `half_close=True` sends the final response, then
closes only the caller's write side. The harness keeps reading the door's
output. Only the last step may half-close or disconnect.

The DOORDROP fixture uses a UTF-8 file and a raw socket. The key defaults
to `ID-{node}`. Use up to 64 ASCII letters, digits, dots, underscores and
hyphens, starting with a letter or digit. The independent account
accepts 0 through 2147483647 and defaults to the node. This format accepts security levels 0 to 99.

## DOOR.SYS round trips

Pass `drop_format="gap"` or `"wildcat"`. Use whole command arguments for
both placeholders. These fixtures use a raw socket, 80 columns, IBM437 and a numeric
account of up to 254 digits. After the child exits,
[`returned_drop`](#results-and-failures) contains the final primary file
bytes when available. The harness does not collect companion files.

```python
from opendoors.testing import run_door

account = "17".zfill(254)
for layout in ("gap", "wildcat"):
    run = run_door([executable, "--drop", "{drop}", "--socket", "{handle}"],
                   drop_format=layout, user_id=account)
    assert run.returncode == 0
    assert run.returned_drop is not None
    assert run.returned_drop.splitlines()[25] == account.encode("ascii")
```

To exercise wrapped conference lists, supply `continuations=("1,2", "3,4")`.
Each entry adds one comma-bearing line before the protocol field.
Embedded byte 0x1A is data. CR, LF and NUL are invalid in the field. All later
physical line numbers shift by that count. The 64-line limit leaves room
for 33 continuations in GAP and 12 in Wildcat.

This example assumes a child that exits without waiting for a response.
Supply scripted replies when testing an interactive game.

## Example

Build the Hello example for your language. Run the test from the directory
containing the executable, adjusting the file name as needed.

```python
from pathlib import Path
from opendoors.testing import run_door

hello = Path("ex_hello").resolve()
run = run_door([hello], [(b"Press any key", b"x")], timeout=5)
assert run.returncode == 0, run.stderr
assert b"Hello world!" in run.transcript
```

For Python pass `[sys.executable, absolute_script_path]`. To check post-disconnect
accounting, supply a working directory containing disposable game data.

```python
from tempfile import TemporaryDirectory

with TemporaryDirectory() as game:
    run = run_door([investigation], [(b"Case?", b"1\r"), (b"Clue?", None)],
                   cwd=game, user="Renée", user_id="42", encoding="UTF-8")
    assert attempt_recorded(Path(game), "42"), run.stderr
```

## Multiplayer fixtures

**The default BBSDEV ID is tied to the node.** Changing the name on the
same node reuses the same persistent caller ID. Supply both fields when
two players share one working directory.

```python
with TemporaryDirectory() as game:
    for name, account in [("Alice", "P-1"), ("Bob", "P-2")]:
        result = run_door([hello], [(b"Press any key", b"x")],
                          cwd=game, node=1, user=name, user_id=account)
        assert result.returncode == 0, result.stderr
```

## Coordinate and pace replies

Use `Reply(data, delay=0, interval=0, signal=None, wait_for=None, half_close=False)` as a
response. When the prompt matches, the harness sets the `signal` event,
waits for `wait_for`, delays the first byte, then waits `interval` between
bytes. Delays are finite nonnegative seconds. Each wait counts against
the original caller timeout. A delay controls when bytes are sent.
The operating system can still coalesce reads.

The following example holds Alice at a prompt while Bob completes a
second call. Replace the Hello prompts with prompts from a game that
shares the disposable working directory.

```python
from concurrent.futures import ThreadPoolExecutor
from tempfile import TemporaryDirectory
from threading import Event
from opendoors.testing import Reply, run_door

ready, resume = Event(), Event()
with TemporaryDirectory() as game, ThreadPoolExecutor() as pool:
    reply = Reply(b"x", signal=ready, wait_for=resume)
    alice = pool.submit(run_door, [hello], [(b"Press any key", reply)],
                        cwd=game, user="Alice", user_id="P-1", node=1, timeout=30)
    try:
        assert ready.wait(5)
        bob = run_door([hello], [(b"Press any key", Reply(b"x", delay=0.1))],
                       cwd=game, user="Bob", user_id="P-2", node=2)
        assert bob.returncode == 0, bob.stderr
    finally:
        resume.set()
    assert alice.result().returncode == 0
```

For a split arrow sequence, use `Reply(b"\x1b[A", interval=0.03)`.
The interval applies between individual bytes, including UTF-8 continuation
bytes. A stalled event raises `CallerTimeout` and the child is reaped.

### Synchronize a disconnect

Hold a caller at a prompt while another operation runs. An empty reply
signals the event without submitting a keystroke. The next step matches
an empty prompt immediately after the wait and closes the socket. The
door can then record the interrupted attempt.

```python
from concurrent.futures import ThreadPoolExecutor
from threading import Event
from opendoors.testing import Reply, run_door

ready, disconnect = Event(), Event()
steps = [(b"play?", Reply(b"", signal=ready, wait_for=disconnect)),
         (b"", None)]
with ThreadPoolExecutor() as pool:
    caller = pool.submit(run_door, command, steps, node=1, timeout=15)
    try:
        assert ready.wait(5)
        # Run the competing node or check a lock here.
        assert not caller.done()
    finally:
        disconnect.set()
    result = caller.result()
    assert result.returncode == 0, result.stderr
```

Set `command` to the argument list for a door that prompts with `play?`
and handles disconnects with status zero. Adjust the expected status for
a door that returns the carrier-loss errorlevel. Give competing nodes the
same disposable `cwd`, separate node numbers and explicit caller IDs.

## Type-2 DOOR32

```python
for positional in ([], ["{handle}"]):
    run = run_door([game_exe, "--drop", "{drop}", *positional],
                   drop_format="door32", user_id="17", ansi=True,
                   extensions=["", "Example extension"])
    assert run.returncode == 0, run.stderr
    assert run.transcript.startswith(b"\xff\xfd\x05")
```

Adapt the arguments to the game's syntax. Whole arguments `{drop}` and
`{handle}` expand to the temporary absolute path and the inherited socket
number in DOOR32 mode. The latter lets a launcher test historical positional
arguments. An explicit `--socket` would select raw transport and suppress
the opening Telnet DO STATUS. Use `{drop}` when supplying `cwd`. Otherwise
the child can also discover `door32.sys` in its private directory.

The record uses CP437, 38400 baud, 45 minutes and the same name for both
name fields. Omitting `user_id` or passing `None` uses the node. Supply
decimal digits in 0 through 2147483647 to set the account. Pass `user_id=""`
for an empty fifth line, distinct from `user_id="0"`. This fixture does
not relax the application's inspection policy. BBSDEV still requires a
nonempty ID. DOOR32 cannot specify geometry or UTF-8, so leave
the dimension and encoding arguments at their defaults. Optional
`extensions` append CP437 strings after line 11, each terminated with CRLF.
Blank lines are permitted. Embedded CR, LF and NUL are rejected. Only
DOOR32 accepts extension lines.

## run_door

```python
run_door(command, steps=(), *, cwd=None, env=None, timeout=12,
         user="Ada", user_id=None, node=1, security=42,
         columns=80, rows=25, ansi=False, encoding="IBM437",
         drop_format="bbsdev", extensions=(), continuations=(), user_number=None) -> DoorRun
```

Pass an argument sequence, with the executable first. Use absolute paths.
Each call starts a fresh process with a private drop file, an inherited
loopback TCP socket, local display disabled and standard input closed to
input. The Unix launcher passes only the caller descriptor in addition to
standard streams. Windows uses a handle list and retains the launcher's
socket until the process exits. No external BBS is required.

The default working directory disappears after the call. Supply `cwd` to share
fixtures between calls or examine changes. Always use test data. The door
can modify any file accessible to it. `env` supplements the child environment.
The launcher controls `BBSDEV_DRP` and `OPENDOORS_LOCAL_DISPLAY`.

Script steps pair a byte prompt with bytes, a `Reply` or `None`. Each prompt matches the next literal
occurrence after the previous match, including across network reads. Use
an empty prompt to send immediately, an empty reply to observe without
sending, and `None` as the last reply to disconnect. Include any needed CR
or LF in the reply. The transcript contains raw bytes from the door, including
terminal escapes and echoed input. The harness performs no Telnet negotiation.

Use nonempty single-line names and IDs without surrounding whitespace.
Only DOOR32 accepts an empty ID. The default security level is 42.
The harness accepts the following inclusive ranges and terminal settings.

| `drop_format` | `security` | Default `user_id` | Terminal encoding and size |
| --- | --- | --- | --- |
| `"bbsdev"` | 0–65535 | `ID-{node}` | IBM437 or UTF-8, configurable columns and rows |
| `"doordrop"` | 0–99 | `ID-{node}` | IBM437 or UTF-8, configurable columns and rows |
| `"door32"` | 0–65535 | Decimal node | IBM437, leave the defaults at 80×25 |
| `"gap"`, `"wildcat"` | 0–65535 | Decimal node | IBM437, 80 columns and configurable rows |

Node and configurable dimensions range from 1 through 65535. The fixture
file itself uses UTF-8 for BBSDEV and DOORDROP, CP437 for DOOR32 and DOOR.SYS.

## Results and failures

Check `DoorRun.returncode` explicitly. A nonzero status can be an expected
result of a test. The harness keeps the raw caller `transcript` separate
from the child's `stdout` and `stderr`. The `encoding` and `telnet` fields
describe how `text()` decodes the transcript.

For every format, `returned_drop` is a snapshot of the primary file at
its original path after the child exits and before the temporary directory
is removed. The harness reads it even after a nonzero exit. A regular
file yields `bytes`, including `b""` for an empty file. A missing file,
symlink or other non-regular entry yields `None`. A replacement at the same
path can appear here, so compare the bytes you expect to survive.

`result.text()` decodes the configured encoding and replaces malformed
sequences. In DOOR32 mode it removes Telnet commands and subnegotiations
and unquotes doubled IAC bytes. It leaves CR and NUL unchanged. Use
`result.text(strip_ansi=True)` to remove CSI and OSC sequences for text
checks. This does not emulate cursor movement or changes to screen cells.
Always use `transcript` for wire assertions. Scripts send exact bytes,
including any required Telnet replies.

A positive timeout in seconds covers all prompts and process exit together.
`CallerTimeout` is both a `TimeoutError` and a `CallerError`. A missing prompt
or failed exchange raises `CallerError`. Both expose the pending `prompt`
(or `None` during exit) and partial `result` after the child has been reaped.
Process creation errors propagate directly. The harness manages the launched
process only. It does not manage grandchildren.
