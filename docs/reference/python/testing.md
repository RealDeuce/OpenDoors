# Scripted callers

Use `opendoors.testing` from the Python package to drive an executable
written in any of the five languages. The door needs to accept a BBSDEV
socket launch. The test process never opens its own door session.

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

## run_door

```python
run_door(command, steps=(), *, cwd=None, env=None, timeout=12,
         user="Ada", user_id=None, node=1, security=42,
         columns=80, rows=25, ansi=False, encoding="IBM437") -> DoorRun
```

Pass an argument sequence, with the executable first. Use absolute paths.
Each call starts a fresh process with a unique BBSDEV file, an inherited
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
whitespace. The default ID is `ID-` followed by the node. Node and dimensions
range from 1 through 65535. Security ranges from 0 through 65535. Choose
`IBM437` or `UTF-8` for the terminal. The record itself uses UTF-8.

## Results and failures

`DoorRun` contains `returncode`, `transcript`, `stdout` and `stderr`. Check the
exit status explicitly. A nonzero status can be an expected result of a test.
The harness drains final output and keeps process diagnostics separate.

A positive timeout in seconds covers all prompts and process exit together.
`CallerTimeout` is both a `TimeoutError` and a `CallerError`. A missing prompt
or failed exchange raises `CallerError`. Both expose the pending `prompt`
(or `None` during exit) and partial `result` after the child has been reaped.
Process creation errors propagate directly. The harness manages the launched
process only. It does not manage grandchildren.
