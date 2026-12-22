"""Vote storage, concurrent updates and interoperability with C Vote."""
from contextlib import ExitStack
from pathlib import Path
import struct
import sys
import tempfile

from remote import launch, until


MENU = b"option of your choice"


def play(root, program, steps, **options):
    with launch(root, [program], ansi=False, **options) as peer:
        for prompt, data in steps:
            until(peer, prompt)
            peer.sendall(data)


def add(root, program):
    play(root, program, [(MENU, b"AFruit?\rApple\rPear\r\rNY"),
                         (MENU, b"E")], user="Renée", node=1)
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
            until(peer, MENU)
            peer.sendall(b"V1")
            until(peer, b"Enter answer number")
        for peer in peers:
            peer.sendall(b"2\r")
        results = [until(peer, b"Press [ENTER]") for peer in peers]
        for peer in peers:
            peer.sendall(b"\r\rE")
    if sum(b"TOTAL:" in r for r in results) != voters or sum(b"Already voted" in r for r in results) != 1:
        raise AssertionError(results)
    totals(root, voters, voters + 1)
    if struct.unpack_from("<I", (root / "vote.qst").read_bytes(), 560) != (voters,):
        raise AssertionError("incorrect answer total")
    play(root, program, [(MENU, b"V"), (b"voted on all", b"\rR1"),
                         (f"TOTAL: {voters}".encode(), b"\rQE")], node=voters + 3, user=f"Voter {voters + 1}")
    totals(root, voters, voters + 1)


def append(root, program):
    play(root, program, [(MENU, b"AFruit?\rApple\r\rYY"),
                         (MENU, b"R"), (b"no questions that you have voted on", b"\rV1"),
                         (b"Enter answer number", b"A\rP\x82che\r"),
                         (b"100%     " + b"=" * 31, b"\r\rE")])
    (root / "door.cfg").write_text("ViewUnanswered Yes\n", encoding="ascii")
    play(root, program, [(MENU, b"R1"), (b"Question created by Fixture Caller on ", b""),
                         (b"P\x82che", b""), (b"TOTAL: 1", b"\rQE")],
         node=2, user="Ada")
    totals(root, 1, 2)
    data = (root / "vote.qst").read_bytes()
    if data[104:110] != b"P\x82che\0" or struct.unpack_from("<I", data, 560) != (1,):
        raise AssertionError("wrong appended answer")


def last_answer(root, program):
    # A second caller fills the final slot while the first types an answer.
    play(root, program, [(MENU, b"AFruit?\r" + b"Apple\r" * 14 + b"\rYYE")])
    with launch(root, [program], node=2, user="Ada", ansi=False) as peer:
        until(peer, MENU)
        peer.sendall(b"V1A\r")
        until(peer, b"Please enter your new answer")
        play(root, program, [(MENU, b"V1A\rPear\r"), (b"TOTAL: 1", b"\r\rE")],
             node=3, user="Bob")
        peer.sendall(b"Orange\r")
        response = until(peer, b"Press [ENTER]")
        peer.sendall(b"\rE")
    assert b"maximum number of answers" in response, response
    totals(root, 1, 3)
    assert (root / "vote.usr").read_bytes()[236 + 36] == 0
    assert (root / "vote.qst").read_bytes()[520:525] == b"Pear\0"


def errors(root, program):
    for name in ("vote.usr", "vote.qst"):
        path = root / name
        path.write_bytes(b"truncated")
        play(root, program, [(b"record format", b"\r")], expected=1, error_text=b"record")
        if path.read_bytes() != b"truncated":
            raise AssertionError("damaged input was overwritten")
        path.unlink()
    add(root, program)
    old = (root / "vote.qst").read_bytes()
    (root / "vote.qst.new").write_bytes(b"recovery")
    play(root, program, [(MENU, b"V11\r"), (b"Unable to write", b"\rE")],
         user="Renée", error_text=b"vote.qst.new")
    if (root / "vote.qst").read_bytes() != old or (root / "vote.qst.new").read_bytes() != b"recovery":
        raise AssertionError("failed replacement damaged a file")
    totals(root, 0, 1)


def interop(root, program, native):
    add(root, program)
    play(root, native, [(MENU, b"V1"), (b"Enter answer number", b"1\r"),
                        (b"TOTAL: 1", b"\r\rE")], user="Bert", node=2)
    play(root, program, [(MENU, b"V"), (b"voted on all", b"\rR1"),
                         (b"TOTAL: 1", b"\rQE")], user="Bert", node=3)
    play(root, program, [(MENU, b"V12\r"), (b"TOTAL: 2", b"\r\rE")],
         user="Ada", node=4)
    play(root, native, [(MENU, b"R1"), (b"TOTAL: 2", b"\rQE")],
         user="Ada", node=5)
    totals(root, 2, 3)

    # Compare the same split vote in both renderers, including creator,
    # date, percentages, graph widths, colors and key-by-key navigation.
    for ansi in (False, True):
        screens = []
        for exe in (native, program):
            with launch(root, [exe], user="Ada", node=6, ansi=ansi) as peer:
                until(peer, MENU)
                peer.sendall(b"R1")
                screens.append(until(peer, b"TOTAL: 2"))
                peer.sendall(b"\rQE")
        assert screens[0] == screens[1], screens


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        test = {"append": append, "contention": contention, "errors": errors,
                "interop": interop, "last_answer": last_answer}[sys.argv[2]]
        test(Path(work).resolve(), sys.argv[1], *sys.argv[3:])
