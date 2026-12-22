"""Pass the C++ Ski binary twice, or use Rust Ski as the second binary."""
from pathlib import Path
import sys
import tempfile
import time

from remote import launch, until


def check(root, services, first, second):
    scores = root / "ski-rust.tsv"
    rust = second != first
    with launch(root, [first], node=1, user="Ada") as one, \
            launch(root, [second], node=2, user="Renée", expected=10 if rust else 0) as two:
        if rust:
            until(two, b"[E] to Exit:")
            two.sendall(b"\r")
            # Wait for the second frame so both entries will have nonzero scores.
            until(two, b"\xfe")
            until(two, b"\xfe")
        else:
            until(two, b"Score 1")
        until(one, b"Score 1")
        with launch(root, [services, "ski_holder"], node=3) as holder:
            until(holder, b"held")
            one.sendall(b"q")
            two.sendall(b"q"*30 if rust else b"q")
            # Even after both sessions quit, the existing lock must defer both saves.
            # Already queued frame bytes cannot tell us that a node has quit.
            # Leave the sockets alone and watch the shared file under the lock.
            time.sleep(.3)
            if scores.exists():
                raise AssertionError("score file appeared under lock")
            holder.sendall(b"r")
            until(holder, b"free")
        until(one, b"Final score")
        if rust:
            until(two, b"return to menu:")
            two.sendall(b"\rE")
        else:
            until(two, b"Final score")
    lines = scores.read_text(encoding="utf8").splitlines()
    if lines[0] != "SKI2" or sorted(line.split("\t")[1] for line in lines[1:]) != ["Ada", "Renée"]:
        raise AssertionError(lines)
    for program in (first, second):
        menu = rust and program == second
        with launch(root, [program], encoding="UTF-8", expected=10 if menu else 0) as peer:
            if menu:
                until(peer, b"[E] to Exit:")
                peer.sendall(b"H")
            table = until(peer, b"to continue:" if menu else b"Steer")
            if b"Ada" not in table or "Renée".encode() not in table:
                raise AssertionError(table)
            peer.sendall(b"\rE" if menu else b"Q")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(work).resolve(), *sys.argv[1:])
