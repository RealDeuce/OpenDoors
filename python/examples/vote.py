"""Share the C and Rust Vote records and their named reservations."""
from collections.abc import Callable
from datetime import timedelta
import os
from pathlib import Path
import sys
from struct import Struct
from time import ctime, time
from typing import TypeVar

from opendoors import Door, TimeRemaining, Unsupported

U32 = Struct("<I")
T = TypeVar("T")
Records = list[bytearray]
PAGE_KEYS = "123456789ABCDEFGH"
CHOICES = "VRADPEH"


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


class AnswersFull(ValueError):
    """Another voter filled the final slot while we waited for input."""


def append(row: bytearray, answer: bytes) -> int:
    count = number(row, 552)
    if count >= 15:
        raise AnswersFull
    row[72+count*32:104+count*32] = record(answer, 32)
    U32.pack_into(row, 556 + count*4, 0)
    U32.pack_into(row, 552, count+1)
    return count


def colored(door: Door, text: str) -> None:
    """V6 still prints the text when the terminal cannot change colors."""
    try:
        door.print_colored(text)
    except Unsupported:
        if door.ansi or door.avatar:
            raise


def pause(door: Door, message: str = "") -> None:
    if message:
        door.print(message + "\n\r")
    colored(door, "`bright white`Press [ENTER] to continue.\n\r")
    door.answer_byte(b"\n\r")


def rule(door: Door) -> None:
    door.repeat("─" if door.ansi or door.avatar else "-", 79)
    door.print("\n\r")


def heading(door: Door, title: str) -> None:
    door.clear_screen()
    colored(door, f"`bright red`{title.center(78).rstrip()}\n\r`dark red`")
    rule(door)


def menu(door: Door) -> str:
    door.clear_screen()
    choice = door.menu("VOTE", CHOICES)
    if choice is not None:
        return choice

    colored(door, "`bright red`                     Vote - OpenDoors 6.00 example program\n\r"
                       "`dark red`")
    rule(door)
    colored(door, "\n\r\n\r`dark green`")
    for key, label in (
        ("V", "Vote on a question"),
        ("R", "View the results of question"),
        ("A", "Add a new question"),
        ("P", "Page system operator for chat"),
        ("E", "Exit door and return to the BBS"),
        ("H", "End call (hangup)"),
    ):
        colored(door, f"                        [`bright green`{key}`dark green`] {label}\n\r\n\r")
    left = door.time_remaining
    minutes = 32767 if left is TimeRemaining.AT_MAXIMUM else left // timedelta(minutes=1)
    colored(door, "\n\r`bright white`Press the key corresponding to the option of your choice. "
                       f"({minutes} mins)\n\r`dark green`")
    return door.answer(CHOICES)


def creator_bytes(name: str, encoding: str) -> bytes:
    data = name.encode(encoding, errors="replace")
    if len(data) > 35:
        # Drop only a partial final character from the encoded prefix.
        data = data[:35].decode(encoding, errors="ignore").encode(encoding)
    return data


def add(door: Door) -> None:
    heading(door, "Add A Question")
    colored(door, "\n\r`bright green`Enter Your Question (blank line cancels)\n\r"
                       "`dark green`[" + "-" * 70 + "]\n\r ")
    title = door.read_line(70)
    if not title:
        return
    encoding = door.terminal.encoding
    row = bytearray(664)
    row[:72] = record(title.encode(encoding), 72)
    colored(door, "\n\r`bright green`Enter Possible Answers (blank line when done)\n\r"
                       "`dark green`   [------------------------------]\n\r")
    for i in range(15):
        colored(door, f"`bright green`{i+1:2}: `dark green`")
        answer = door.read_line(30)
        if not answer:
            break
        append(row, answer.encode(encoding))
    if not number(row, 552):
        return
    colored(door, "\n\r`bright green`Should voters be able to add their own options? (Y/N) `dark green`")
    opened = door.answer("YN") == "Y"
    door.print(("Yes" if opened else "No") + "\n\r\n\r")
    colored(door, "`bright green`Do you wish to save this new question? (Y/N) `dark green`")
    if door.answer("YN") == "N":
        return
    U32.pack_into(row, 620, int(opened))
    row[624:660] = record(creator_bytes(door.user.name, encoding), 36)
    created = int(time())
    if not 0 <= created <= 0xffffffff:
        pause(door, "Unable to represent the question creation time.")
        return
    U32.pack_into(row, 660, created)

    def insert(rows: Records) -> bool:
        if len(rows) >= 200:
            return False
        rows.append(row)
        return True

    try:
        added = access(door, False, insert)
    except OSError:
        pause(door, "Unable to write to question file.")
        return
    if added:
        door.log(f"User adding questions: {title}")
    else:
        pause(door, "Cannot add another question, Vote is limited to 200 questions.")


def select_question(door: Door, caller: bytes, results: bool, view_all: bool,
                    page: int) -> tuple[int, int] | None:
    flags = access(door, True, lambda rows: user(rows, caller)[36:])
    questions = access(door, False, lambda rows: rows)
    if not questions and not Path("vote.qst").exists():
        pause(door, "\n\rNo questions have been created so far.")
        return None
    eligible = [i for i in range(len(questions)) if bool(flags[i]) == results or (results and view_all)]
    if not eligible:
        if not results:
            message = "You have voted on all the questions."
        elif view_all:
            message = "There are no questions."
        else:
            message = "There are no questions that you have voted on."
        pause(door, "\n\r" + message)
        return None

    title = "View Results" if results else "Vote On A Question"
    encoding = door.terminal.encoding
    last = (len(eligible) - 1) // len(PAGE_KEYS)
    page = min(page, last)
    while True:
        heading(door, title)
        start = page * len(PAGE_KEYS)
        visible = eligible[start:start + len(PAGE_KEYS)]
        for key, index in zip(PAGE_KEYS, visible):
            colored(door, f"`bright green`{key}.`dark green` ")
            door.print(field(questions[index][:72]).decode(encoding) + "\n\r")
        colored(door, f"\n\r`bright white`[Page {page+1}]  Choose a question or")
        choices = PAGE_KEYS[:len(visible)] + "Q"
        if page < last:
            door.print(" [N]ext page,")
            choices += "N"
        if page:
            door.print(" [P]revious page,")
            choices += "P"
        door.print(" [Q]uit.\n\r")
        key = door.answer(choices)
        if key == "Q":
            return None
        if key in PAGE_KEYS:
            return visible[PAGE_KEYS.index(key)], page
        page += 1 if key == "N" else -1


def response(door: Door, row: bytearray) -> int | bytes | None:
    """Return an existing answer index, new answer bytes, or None to quit."""
    count = number(row, 552)
    opened = bool(number(row, 620)) and count < 15
    encoding = door.terminal.encoding
    while True:
        door.clear_screen()
        colored(door, "`bright red`")
        door.print(field(row[:72]).decode(encoding) + "\n\r\n\r")
        for i in range(count):
            colored(door, f"`bright green`{i+1}. `dark green`")
            door.print(field(row[72+32*i:104+32*i]).decode(encoding) + "\n\r")
        colored(door, "\n\r`bright white`Enter answer number, ")
        if opened:
            door.print("[A] to add your own response, ")
        colored(door, "[Q] to quit: `dark green`")
        choice = door.read_line(2).upper()
        door.print("\n\r")
        if choice == "Q":
            return None
        if choice.isdecimal() and 1 <= int(choice) <= count:
            return int(choice) - 1
        if choice == "A" and opened:
            colored(door, "`bright green`Please enter your new answer:\n\r"
                               "`dark green`[------------------------------]\n\r ")
            extra = door.read_line(30)
            if extra:
                return extra.encode(encoding)
        pause(door, "That is not a valid response.")


def cast(door: Door, caller: bytes, index: int, row: bytearray, choice: int | bytes) -> bytearray | None:
    flag = 36 + index

    def claim(rows: Records) -> bool:
        voter = user(rows, caller)
        if voter[flag]:
            return False
        voter[flag] = 1
        return True

    def increment(rows: Records) -> bytearray:
        current = rows[index]
        if current[:72] != row[:72] or current[624:] != row[624:]:
            raise ValueError("question changed")
        if isinstance(choice, bytes):
            if not number(current, 620):
                raise ValueError("question closed")
            answer = append(current, choice)
        else:
            answer = choice
        if answer >= number(current, 552):
            raise ValueError("answer removed")
        for offset in (556 + 4*answer, 616):
            U32.pack_into(current, offset, number(current, offset) + 1)
        return current

    def undo(rows: Records) -> None:
        user(rows, caller)[flag] = 0

    # One ticket at a time. Recheck the caller after the prompt and undo
    # the claim if the second file cannot be replaced.
    if not access(door, True, claim):
        pause(door, "You have voted on all the questions.")
        return None
    try:
        return access(door, False, increment)
    except BaseException:
        access(door, True, undo)
        raise


def display_results(door: Door, row: bytearray) -> None:
    door.clear_screen()
    total = number(row, 616)
    if not total:
        pause(door, "Nobody has voted on this question yet.")
        return
    encoding = door.terminal.encoding
    colored(door, "`bright red`")
    door.print(field(row[:72]).decode(encoding) + "\n\r")
    created = number(row, 660)
    try:
        date = ctime(created)
    except (OverflowError, ValueError, OSError):
        date = f"epoch second {created} UTC"
    colored(door, "`dark red`Question created by ")
    raw = field(row[624:660])
    try:
        creator = raw.decode(encoding)
    except UnicodeDecodeError:
        creator = raw.decode("cp437")
    door.print(f"{creator} on {date}\n\r")
    colored(door, "`bright green`Response                        Votes  Percent  Graph\n\r`dark green`")
    rule(door)
    bar = "▄" if door.ansi or door.avatar else "="
    for i in range(number(row, 552)):
        label = field(row[72+32*i:104+32*i]).decode(encoding)
        votes = number(row, 556 + 4*i)
        percent = votes * 100 // total
        colored(door, "`dark green`")
        door.print(f"{label:30.30}  {votes:<5}  {percent:3}%     ")
        colored(door, "`bright white`")
        door.repeat(bar, min(percent, 100) * 31 // 100)
        door.print("\n\r")
    colored(door, "`dark green`")
    rule(door)
    door.print(f"                         TOTAL: {total}\n\r\n\r")
    pause(door)


def play(door: Door, view_all: bool) -> None:
    caller = door.user.name_bytes
    for users, path, layout in ((True, "vote.usr", "236-byte"), (False, "vote.qst", "664-byte DOS")):
        try:
            access(door, users, lambda rows: None)
        except ValueError as error:
            message = f"{path} is not in the portable {layout} record format."
            door.log(f"Rejected incompatible {path} format")
            print(f"{message} {error}", file=sys.stderr)
            pause(door, message)
            door.exit_process(1)
        except OSError:
            pause(door, f"Unable to access {path}.")
            door.exit_process(1)
    try:
        access(door, True, lambda rows: user(rows, caller))
    except (ValueError, OSError):
        pause(door, "Unable to access user file. File may be locked or full.")
        door.exit_process(1)
    voted = 0
    while True:
        choice = menu(door)
        if choice == "H":
            door.print("\n\rAre you sure you wish to hangup? (Y/N) ")
            if door.answer("YN") == "Y":
                break
        elif choice == "E":
            door.print("Returning to BBS, please wait...\n\r")
            break
        elif choice == "P":
            door.page_sysop()
        elif choice == "A":
            add(door)
        elif choice in "VR":
            results = choice == "R"
            page = 0
            while selected := select_question(door, caller, results, view_all, page):
                index, page = selected
                row = access(door, False, lambda rows: rows[index])
                if not results:
                    answer = response(door, row)
                    if answer is None:
                        break
                    try:
                        updated = cast(door, caller, index, row, answer)
                    except AnswersFull:
                        pause(door, "Sorry, this question already has the maximum number of answers.")
                        break
                    except OSError:
                        pause(door, "Unable to write question to file.")
                        break
                    if updated is None:
                        break
                    row = updated
                    voted += 1
                display_results(door, row)

    door.log(f"User has voted on {voted} question(s)")
    if choice == "H":
        door.hangup()


if __name__ == "__main__":
    settings: dict[str, str] = {}
    with Door.from_args(name="Vote", version="Version 6.00",
                        copyright="Copyright 1991-1996 by Brian Pirie",
                        registry="VOTE.SYN", log_file="vote.log", errors="replace",
                        config_file=True, on_config_line=settings.__setitem__,
                        multiple_personalities=os.name == "nt") as door:
        play(door, settings.get("VIEWUNANSWERED", "").casefold() == "yes")
