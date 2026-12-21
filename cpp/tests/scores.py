"""Verify the shared Ski registry and score format, optionally with Rust."""
from pathlib import Path
import sys
import tempfile
import time

from remote import launch, until


def check(root, services, first, second):
    scores = root / "ski-rust.tsv"
    with launch(root, [first], node=1, user="Ada") as one, \
            launch(root, [second], node=2, user="Renée") as two:
        for peer in (one, two):
            until(peer, b"Score 0")
        with launch(root, [services, "ski_holder"], node=3) as holder:
            until(holder, b"held")
            for peer in (one, two):
                peer.sendall(b"q")
            # Even after both sessions quit, the existing lock must defer both saves.
            # Already queued frame bytes cannot tell us that a node has quit.
            # Leave the sockets alone and watch the shared file under the lock.
            time.sleep(.3)
            if scores.exists():
                raise AssertionError("score file appeared under lock")
            holder.sendall(b"r")
            until(holder, b"free")
        for peer in (one, two):
            until(peer, b"Final score")
    lines = scores.read_text(encoding="utf8").splitlines()
    if lines[0] != "SKI1" or sorted(line.split("\t")[1] for line in lines[1:]) != ["Ada", "Renée"]:
        raise AssertionError(lines)
    for program in (first, second):
        with launch(root, [program], encoding="UTF-8") as peer:
            table = until(peer, b"Steer")
            if b"Ada" not in table or "Renée".encode() not in table:
                raise AssertionError(table)
            peer.sendall(b"Q")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(work).resolve(), *sys.argv[1:])
