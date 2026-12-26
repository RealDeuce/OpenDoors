# Scripted callers

Use `opendoors.testing` from the Python package to drive an executable
written in any of the five languages. Choose a BBSDEV socket launch or
a type-2 DOOR32 Telnet caller. The test process never opens its own door session.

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

## Type-2 DOOR32

```python
for positional in ([], ["{handle}"]):
    run = run_door([game_exe, "--drop", "{drop}", *positional],
                   drop_format="door32", user_id="17", ansi=True)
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
name fields. The account number defaults to the node. Supply decimal digits
in 0 through 2147483647. DOOR32 cannot specify geometry or UTF-8, so leave
the dimension and encoding arguments at their defaults.

## run_door

```python
run_door(command, steps=(), *, cwd=None, env=None, timeout=12,
         user="Ada", user_id=None, node=1, security=42,
         columns=80, rows=25, ansi=False, encoding="IBM437",
         drop_format="bbsdev") -> DoorRun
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

Script steps are pairs of byte strings. Each prompt matches the next literal
occurrence after the previous match, including across network reads. Use
an empty prompt to send immediately, an empty reply to observe without
sending, and `None` as the last reply to disconnect. Include any needed CR
or LF in the reply. The transcript contains raw bytes from the door, including
terminal escapes and echoed input. The harness performs no Telnet negotiation.

Names and IDs must be nonempty single-line text without surrounding
whitespace. For BBSDEV the default ID is `ID-` followed by the node. Node and dimensions
range from 1 through 65535. Security ranges from 0 through 65535. Choose
`IBM437` or `UTF-8` for the terminal. The record itself uses UTF-8.

## Results and failures

`DoorRun` contains `returncode`, `transcript`, `stdout` and `stderr`. Check the
exit status explicitly. A nonzero status can be an expected result of a test.
The harness drains final output and keeps process diagnostics separate.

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
