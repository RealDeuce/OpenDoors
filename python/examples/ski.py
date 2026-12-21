"""Steer down a winding course and share high scores with the Rust door."""
from datetime import timedelta
from pathlib import Path
from random import random
from time import monotonic

from opendoors import Color, Door, KeyKind

SCORES = Path("ski-rust.tsv")
WAIT = timedelta(seconds=10)


def inside(player: int, left: int, width: int) -> bool:
    return left < player < left + width


def load() -> list[tuple[int, str]]:
    if not SCORES.exists():
        return []
    with SCORES.open("rb") as stream:
        data = stream.read(8193)
    if not data:
        return []
    lines = data.decode().split("\n")
    if len(data) > 8192 or lines[0] != "SKI1" or lines[-1] or len(lines) > 17:
        raise ValueError("invalid Ski score file")
    scores = []
    for line in lines[1:-1]:
        value, name = line.split("\t", 1)
        if not 0 <= int(value) <= 0xffffffff or not name.isprintable():
            raise ValueError("invalid Ski record")
        scores.append((int(value), name))
    return scores


def save(score: int, name: str) -> None:
    scores = load()
    scores.append((score, "".join(c for c in name if c.isprintable())))
    scores.sort(key=lambda item: item[0], reverse=True)
    data = "SKI1\n" + "".join(f"{n}\t{who}\n" for n, who in scores[:15])
    temp = SCORES.with_suffix(".tsv.new")
    with temp.open("xb") as stream:
        stream.write(data.encode())
    temp.replace(SCORES)


def play(door: Door) -> None:
    ansi = door.terminal.ansi
    if ansi:
        door.clear_screen()
        door.set_color(Color.LIGHT_CYAN, Color.BLACK)
    for points, name in door.with_reservation("SkiScores", load, WAIT):
        door.println(f"{points:7}   {name}")
    door.println("Steer with arrows or A/D. Press Q to quit.")
    player, left, width, direction, score = 20, 10, 20, 1, 0
    tick = monotonic()
    running = True
    while running and inside(player, left, width):
        line = [" "] * 40
        line[left] = line[left + width] = "/" if direction < 0 else "\\"
        line[player] = "o"
        door.println(f"{''.join(line)} Score {score}  Player {player}")
        tick += 0.12
        while (remaining := tick - monotonic()) > 0:
            key = door.read_key(timedelta(seconds=remaining))
            if key is None:
                break
            if key.char in ("q", "Q", "\x1b"):
                running = False
                break
            if key.kind is KeyKind.LEFT or key.char in ("a", "A"):
                player = max(0, player - 1)
            elif key.kind is KeyKind.RIGHT or key.char in ("d", "D"):
                player = min(39, player + 1)
        if random() < 0.1:
            direction *= -1
        if left + direction < 0 or left + width + direction >= 40:
            direction *= -1
        left += direction
        if running and inside(player, left, width):
            score += 1
            if score % 100 == 0 and width > 4:
                width -= 1
    door.println(f"Final score {score}")
    caller = door.user.name
    door.with_reservation("SkiScores", lambda: save(score, caller), WAIT)


if __name__ == "__main__":
    with Door.from_args(name="Ski", version="1.0", registry="ski-rust.syn", errors="replace") as door:
        play(door)
