"""Grand Slalom. Share the portable top fifteen with the other bindings."""
from dataclasses import dataclass
from datetime import datetime, timedelta
from pathlib import Path
import random
import re
from time import time
from typing import NamedTuple
from unicodedata import category

from opendoors import Color, Door, Terminal, Unsupported

SCORES = Path("ski-rust.tsv")
WAIT = timedelta(seconds=10)
FRAME = timedelta(milliseconds=100)
LIMIT = 15


class Score(NamedTuple):
    points: int
    name: str
    played: int


def load(path: Path = SCORES) -> list[Score]:
    try:
        with path.open("rb") as stream:
            data = stream.read(8193)
    except FileNotFoundError:
        return []
    if not data:
        return []
    if len(data) > 8192 or not data.endswith(b"\n"):
        raise ValueError("invalid Ski score file")
    header, *lines = data[:-1].decode("utf-8").split("\n")
    if header != "SKI2" or len(lines) > LIMIT:
        raise ValueError("invalid Ski score file")

    scores = []
    for line in lines:
        points, name, played = line.split("\t")
        for value in (points, played):
            if not value.isascii() or not value.isdecimal() or int(value) > 0xffffffff:
                raise ValueError("invalid Ski score or date")
        if any(category(c) == "Cc" for c in name):
            raise ValueError("invalid Ski player name")
        scores.append(Score(int(points), name, int(played)))
    return scores


def save(score: int, name: str, path: Path = SCORES) -> bool:
    scores = load(path)
    # As in the C game, a new score wins a tie, including for last place.
    position = next((i for i, row in enumerate(scores) if score >= row.points), len(scores))
    if position >= LIMIT:
        return False
    player = "".join(c for c in name if category(c) != "Cc")[:35]
    played = int(time())
    if not 0 <= played <= 0xffffffff or not 0 <= score <= 0xffffffff:
        raise ValueError("invalid Ski score or date")
    scores.insert(position, Score(score, player, played))
    del scores[LIMIT:]
    data = "SKI2\n" + "".join(f"{n}\t{who}\t{stamp}\n" for n, who, stamp in scores)
    temp = path.with_suffix(".tsv.new")
    with temp.open("xb") as stream:
        stream.write(data.encode("utf-8"))
    temp.replace(path)
    return True


def colored(door: Door, text: str) -> None:
    """V6 still prints the text when the terminal cannot change colors."""
    try:
        door.print_colored(text)
    except Unsupported:
        if door.ansi or door.avatar:
            raise


def high_scores(door: Door) -> None:
    door.clear_screen()
    try:
        with door.reservation("SkiScores", WAIT):
            scores = load()
    except (OSError, ValueError):
        colored(door, "`bright red`Unable to access high score file!\n\r")
    else:
        colored(door, "`bright green`Player                            Score     Record Date`dark green`\n\r")
        door.repeat("─", 79)
        door.print("\n\r")
        for points, name, played in scores:
            if not points:
                break
            stamp = datetime.fromtimestamp(played).strftime("%B %d, %Y at %I:%M%p")
            door.print(f"{name:32.32}  {points:<8}  {stamp}\n\r")
    door.repeat("─", 79)
    colored(door, "\n\r\n\r`bright white`Press [ENTER]/[RETURN] to continue: ")
    door.answer_byte(b"\n\r")


def inside(player: int, left: int, width: int) -> bool:
    return left < player < left + width


@dataclass
class Course:
    left: int = 1
    right: int = 32
    player: int = 17
    direction: int = 1
    score: int = 0

    def steer(self, key: str | None) -> None:
        if key in ("q", "Q"):
            self.player -= 1
        elif key in ("w", "W"):
            self.player += 1

    def advance(self) -> bool:
        """Turn or move the banks, returning whether this frame needs a beep."""
        if random.randrange(100) < 10:
            self.direction *= -1
        else:
            self.left += self.direction
            self.right += self.direction
        shrink = (self.score + 1) % 100 == 0
        if shrink:
            if random.randrange(100) < 50:
                self.left += 1
            else:
                self.right -= 1
        if self.left < 1:
            self.direction = 1
            self.left += 1
            self.right += 1
        elif self.right > 79:
            self.direction = -1
            self.left -= 1
            self.right -= 1
        return shrink

    def draw(self, door: Door, terminal: Terminal) -> None:
        spaces = self.left - 1
        if spaces and terminal.ansi:
            door.write_emulated(f"\x1b[{spaces:02}C".encode("ascii"))
        elif spaces:
            door.repeat(" ", spaces)
        if terminal.ansi or terminal.avatar:
            door.set_color(Color.WHITE, Color.RED)
            bank, snow, skier = "▀", "█", "■"
        else:
            bank = "\\" if self.direction > 0 else "/"
            snow, skier = " ", "o"
        door.print(bank)
        door.repeat(snow, self.player - self.left - 1)
        door.print(skier)
        door.repeat(snow, self.right - self.player - 1)
        door.print(bank)


def play(door: Door) -> None:
    terminal = door.terminal
    if terminal.ansi or terminal.avatar:
        door.set_color(Color.WHITE, Color.DARK_GREY)
    door.clear_screen()
    if terminal.ansi or terminal.avatar:
        door.set_attribute(Color.WHITE.value)
    course = Course()
    while True:
        # The drawing and all steering input share one frame deadline.
        deadline = door.elapsed + FRAME
        course.draw(door, terminal)
        backup = course.right - course.player + 1
        if course.advance():
            door.print("\a")
        while event := door.read_event_until(deadline):
            course.steer(event.key.char)
        if not inside(course.player, course.left, course.right - course.left):
            break
        course.score += 1
        if terminal.ansi:
            door.write_emulated(f"\x1b[{backup:02}D".encode("ascii"))
            door.set_color(Color.WHITE, Color.GREY)
            door.print("▓")
            door.set_color(Color.WHITE, Color.DARK_GREY)
        door.println()

    if terminal.ansi or terminal.avatar:
        door.set_color(Color.GREY, Color.BLACK)
    door.clear_screen()
    colored(door, "`bright red`       !!! Game Over !!!\n\r\n\r"
                  "`dark green`You have veered off the course!\n\r\n\r")
    door.print(f"Your Score is: {course.score}\n\r")
    try:
        with door.reservation("SkiScores", WAIT):
            ranked = save(course.score, door.user.name)
    except (OSError, ValueError):
        colored(door, "`bright red`Unable to access high score file!\n\r")
    else:
        if ranked:
            door.print("Congratulations! You have made it to the high score list!\n\r")
    colored(door, "`bright white`\n\rPress [ENTER]/[RETURN] to return to menu: ")
    door.answer_byte(b"\n\r")


def menu(door: Door) -> None:
    while True:
        door.clear_screen()
        colored(door, "`bright white`                █▀▀ █▀▄ █▀▄ █▄ █ █▀▄   █▀▀ █   █▀█ █   █▀█ █▀█▀█\n\r")
        # The red rule runs through the white letters of the title.
        middle = "────────────────█▀█─█▀▄─█▀█─█─▀█─█─█───▀▀█─█───█▀█─█───█─█─█─█─█───────────────"
        colored(door, "`bright red`" + re.sub(r"[^─]+", r"`bright white`\g<0>`bright red`", middle))
        colored(door, "\n\r`bright white`                ▀▀▀ ▀ ▀ ▀ ▀ ▀  ▀ ▀▀    ▀▀▀ ▀▀▀ ▀ ▀ ▀▀▀ ▀▀▀ ▀ ▀ ▀\n\r\n\r")
        colored(door, "`dark green`Prepare yourself for the challenge of Grand Slalom downhill skiing!\n\r\n\r"
                      "When `flashing dark green`playing`dark green` the game, press:\n\r"
                      "          [`bright green`Q`dark green`] key to ski left\n\r"
                      "          [`bright green`W`dark green`] key to ski right\n\r\n\r"
                      "All that you have to do is ski within the slalom course.\n\r"
                      "It may sound easy - but be warned - it gets harder as you go!\n\r"
                      "(Each time you hear the beep, the course becomes a bit narrower.)\n\r\n\r"
                      "`bright white`Now, press [ENTER] to begin game, [H] to view High Scores, [E] to Exit: ")
        choice = door.answer_byte(b"HE\n\r")
        if choice == ord("E"):
            door.print("\n\rGoodbye from SKIGAME!\n\r")
            door.exit_process(10)
        elif choice == ord("H"):
            high_scores(door)
        else:
            play(door)


if __name__ == "__main__":
    with Door.from_args(name="Grand Slalom", version="Version 6.00",
                        copyright="Copyright 1991-1996 by Brian Pirie",
                        registry="ski-rust.syn", errors="replace") as door:
        menu(door)
