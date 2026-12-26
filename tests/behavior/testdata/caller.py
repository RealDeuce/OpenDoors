"""An external caller needs only the public package and the door commands."""
from pathlib import Path
import sys

from opendoors.testing import run_door

here = Path(__file__).resolve().parent
commands = [[here / ("hello-" + name)] for name in ("c", "cpp", "go", "rust")]
commands.append([sys.executable, "-B", here / "hello.py"])
for command in commands:
    result = run_door(command, [(b"Press any key to return to the BBS!", b"x")])
    if result.returncode or b"Hello world!" not in result.transcript:
        raise AssertionError((command, result))
print("5/5 example doors passed with the public caller")
