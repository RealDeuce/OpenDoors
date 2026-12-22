"""Vote storage, concurrent updates and interoperability with C Vote."""
from contextlib import ExitStack
from pathlib import Path
import struct
import sys
import tempfile

from remote import launch, until


def play(root, program, steps, **options):
    with launch(root, [program], ansi=False, **options) as peer:
        for prompt, data in steps:
            until(peer, prompt)
            peer.sendall(data)


def add(root, program):
    play(root, program, [(b"[E]xit", b"AFruit?\rApple\rPear\r\rNY"),
                         (b"Question saved", b"E")], user="Renée", node=1)
    data = (root / "vote.qst").read_bytes()
    if (len(data) != 664 or data[:7] != b"Fruit?\0" or data[72:78] != b"Apple\0"
            or data[104:109] != b"Pear\0" or data[624:631] != "Renée\0".encode()
            or struct.unpack_from("<I", data, 552) != (2,)):
        raise AssertionError(data)
    if not (root / "VOTE.SYN").exists():
        raise AssertionError("registry missing")


def totals(root, count, users):
    data = (root / "vote.qst").read_bytes()
    records = (root / "vote.usr").read_bytes()
    if (struct.unpack_from("<I", data, 616)[0] != count or len(records) != 236 * users
            or sum(records[36::236]) != count):
        raise AssertionError((data, records))


def contention(root, program):
    add(root, program)
    # Everyone reaches the prompt before anyone votes. The last two
    # sessions deliberately race on the same identity.
    voters = 8
    with ExitStack() as sessions:
        peers = [sessions.enter_context(launch(root, [program], node=node, ansi=False,
                                                user=f"Voter {min(node, voters + 1)}"))
                 for node in range(2, voters + 3)]
        for peer in peers:
            until(peer, b"[E]xit")
            peer.sendall(b"V1\r")
            until(peer, b"Answer number")
        for peer in peers:
            peer.sendall(b"2\r")
        results = [until(peer, b"[E]xit") for peer in peers]
        for peer in peers:
            peer.sendall(b"E")
    if sum(b"Vote recorded" in r for r in results) != voters or sum(b"Already voted" in r for r in results) != 1:
        raise AssertionError(results)
    totals(root, voters, voters + 1)
    if struct.unpack_from("<I", (root / "vote.qst").read_bytes(), 560) != (voters,):
        raise AssertionError("incorrect answer total")
    play(root, program, [(b"[E]xit", b"V1\r"), (b"Already voted", b"R1\r"),
                         (f"Total {voters}".encode(), b"E")], node=voters + 3, user=f"Voter {voters + 1}")
    totals(root, voters, voters + 1)


def append(root, program):
    play(root, program, [(b"[E]xit", b"AFruit?\rApple\r\rYY"),
                         (b"Question saved", b"V1\rA\rP\x82che\r"),
                         (b"P\x82che   1", b"E")])
    play(root, program, [(b"[E]xit", b"R1\r"), (b"P\x82che   1", b"E")],
         node=2, user="Ada")
    totals(root, 1, 2)
    data = (root / "vote.qst").read_bytes()
    if data[104:110] != b"P\x82che\0" or struct.unpack_from("<I", data, 560) != (1,):
        raise AssertionError("wrong appended answer")


def errors(root, program):
    for name in ("vote.usr", "vote.qst"):
        path = root / name
        path.write_bytes(b"truncated")
        play(root, program, [], expected=1, error_text=b"record")
        if path.read_bytes() != b"truncated":
            raise AssertionError("damaged input was overwritten")
        path.unlink()
    add(root, program)
    old = (root / "vote.qst").read_bytes()
    (root / "vote.qst.new").write_bytes(b"recovery")
    play(root, program, [(b"[E]xit", b"V1\r1\r")], user="Renée", expected=1,
         error_text=b"vote.qst.new")
    if (root / "vote.qst").read_bytes() != old or (root / "vote.qst.new").read_bytes() != b"recovery":
        raise AssertionError("failed replacement damaged a file")
    totals(root, 0, 1)


def interop(root, program, native):
    add(root, program)
    play(root, native, [(b"option of your choice", b"V1"), (b"Enter answer number", b"1\r"),
                        (b"TOTAL: 1", b"\r\rE")], user="Bert", node=2)
    play(root, program, [(b"[E]xit", b"V1\r"), (b"Already voted", b"R1\r"),
                         (b"Total 1", b"E")], user="Bert", node=3)
    play(root, program, [(b"[E]xit", b"V1\r2\r"), (b"Vote recorded", b"E")],
         user="Ada", node=4)
    play(root, native, [(b"option of your choice", b"R1"), (b"TOTAL: 2", b"\rQE")],
         user="Ada", node=5)
    totals(root, 2, 3)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        test = {"append": append, "contention": contention, "errors": errors, "interop": interop}[sys.argv[2]]
        test(Path(work).resolve(), sys.argv[1], *sys.argv[3:])
