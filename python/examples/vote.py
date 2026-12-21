"""Share the C and Rust Vote records and their named reservations."""
from collections.abc import Callable
from datetime import timedelta
from pathlib import Path
from struct import Struct
from time import time
from typing import TypeVar

from opendoors import Door

U32 = Struct("<I")
T = TypeVar("T")
Records = list[bytearray]


def field(data: bytearray) -> bytes:
    if 0 not in data:
        raise ValueError("unterminated Vote record")
    return bytes(data[:data.index(0)])


def record(value: bytes, size: int) -> bytes:
    if len(value) >= size or b"\0" in value:
        raise ValueError("invalid Vote record field")
    return value.ljust(size, b"\0")


def number(row: bytearray, offset: int) -> int:
    return int(U32.unpack_from(row, offset)[0])


def validate(rows: Records, users: bool) -> None:
    if len(rows) > (30000 if users else 200):
        raise ValueError("too many Vote records")
    for row in rows:
        if users:
            field(row[:36])
            if max(row[36:]) > 1:
                raise ValueError("bad user record")
        else:
            field(row[:72])
            field(row[624:660])
            if number(row, 552) > 15 or number(row, 620) > 1:
                raise ValueError("bad question record")
            for i in range(number(row, 552)):
                field(row[72+32*i:104+32*i])


def access(door: Door, users: bool, change: Callable[[Records], T]) -> T:
    size, path, lock = ((236, Path("vote.usr"), "VoteUsers") if users else
                        (664, Path("vote.qst"), "VoteQuestions"))

    def update() -> T:
        data = b""
        if path.exists():
            with path.open("rb") as stream:
                data = stream.read(size * (30000 if users else 200) + 1)
        if len(data) % size:
            raise ValueError("truncated Vote record")
        rows = [bytearray(data[i:i+size]) for i in range(0, len(data), size)]
        validate(rows, users)
        result = change(rows)
        updated = b"".join(rows)
        if updated != data:
            validate(rows, users)
            temp = Path(str(path) + ".new")
            with temp.open("xb") as stream:
                stream.write(updated)
            temp.replace(path)
        return result

    return door.with_reservation(lock, update, timedelta(seconds=20))


def user(rows: Records, name: bytes) -> bytearray:
    for row in rows:
        if field(row[:36]) == name:
            return row
    rows.append(bytearray(record(name, 36) + bytes(200)))
    return rows[-1]


def append(row: bytearray, answer: bytes) -> int:
    count = number(row, 552)
    if count >= 15:
        raise ValueError("no more answer slots")
    row[72+count*32:104+count*32] = record(answer, 32)
    U32.pack_into(row, 556 + count*4, 0)
    U32.pack_into(row, 552, count+1)
    return count


def add(door: Door, caller: bytes) -> None:
    encoding = door.terminal.encoding
    door.print("Question > ")
    title = door.read_line(70)
    if not title:
        return
    row = bytearray(664)
    row[:72] = record(title.encode(encoding), 72)
    row[624:660] = record(caller, 36)
    U32.pack_into(row, 660, int(time()))
    for i in range(15):
        door.print(f"Answer {i+1} (blank ends) > ")
        answer = door.read_line(30)
        if not answer:
            break
        append(row, answer.encode(encoding))
    if not number(row, 552):
        return
    door.print("Allow new answers? [Y/N] ")
    U32.pack_into(row, 620, int(door.answer("YN") == "Y"))
    door.print("Save? [Y/N] ")
    if door.answer("YN") == "Y":
        access(door, False, lambda rows: rows.append(row))
        door.log("Question added")
        door.println("Question saved")


def choose(door: Door, caller: bytes, results: bool) -> None:
    encoding = door.terminal.encoding
    questions = access(door, False, lambda rows: rows)
    if not questions:
        door.println("No questions yet.")
        return
    for i, row in enumerate(questions, 1):
        door.println(f"{i}. {field(row[:72]).decode(encoding)}")
    door.print("Question number > ")
    selection = door.read_line(3)
    if not selection.isdecimal() or not 1 <= int(selection) <= len(questions):
        return
    index = int(selection) - 1
    row = questions[index]
    flag = 36 + index
    if not results and access(door, True, lambda rows: user(rows, caller)[flag]):
        door.println("Already voted")
        return
    count = number(row, 552)
    for i in range(count):
        label = field(row[72+32*i:104+32*i]).decode(encoding)
        votes = f"  {number(row, 556+4*i)}" if results else ""
        door.println(f"{i+1}. {label}{votes}")
    if results:
        door.println(f"Total {number(row, 616)}")
        return
    opened = number(row, 620) and count < 15
    door.print("Answer number or [A]dd > " if opened else "Answer number > ")
    choice = door.read_line(2)
    extra = b""
    if opened and choice.upper() == "A":
        door.print("New answer > ")
        extra = door.read_line(30).encode(encoding)
        if not extra:
            return
    elif not choice.isdecimal() or not 1 <= int(choice) <= count:
        return

    def claim(rows: Records) -> bool:
        voter = user(rows, caller)
        if voter[flag]:
            return False
        voter[flag] = 1
        return True

    def increment(rows: Records) -> None:
        current = rows[index]
        if current[:72] != row[:72] or current[624:] != row[624:]:
            raise ValueError("question changed")
        if extra and not number(current, 620):
            raise ValueError("question closed")
        answer = append(current, extra) if extra else int(choice)-1
        if answer >= number(current, 552):
            raise ValueError("answer removed")
        for offset in (556+4*answer, 616):
            U32.pack_into(current, offset, number(current, offset)+1)

    # V6 permits one ticket. Recheck the flag after the prompt and undo
    # the claim if the second file cannot be updated.
    if not access(door, True, claim):
        door.println("Already voted")
        return
    try:
        access(door, False, increment)
    except BaseException:
        access(door, True, lambda rows: user(rows, caller).__setitem__(flag, 0))
        raise
    door.log("Vote recorded")
    door.println("Vote recorded")


def play(door: Door) -> None:
    caller = door.user.name_bytes
    access(door, False, lambda rows: None)
    access(door, True, lambda rows: user(rows, caller))
    while True:
        door.println("[A]dd  [V]ote  [R]esults  [P]age operator  [E]xit")
        key = door.answer("AVRPE")
        if key == "E":
            return
        if key == "A":
            add(door, caller)
        elif key == "P":
            door.page_sysop()
        else:
            choose(door, caller, key == "R")


if __name__ == "__main__":
    with Door.from_args(name="Vote", version="1.0", registry="VOTE.SYN",
                        log_file="vote.log", errors="replace") as door:
        play(door)
