"""A two-question game. Only the final score update holds a database lock."""
from contextlib import closing
from datetime import timedelta
from pathlib import Path
import sqlite3

from opendoors import Door

QUESTIONS = (
    ("Which planet has rings?  A Mercury  B Saturn", "B"),
    ("Which is a prime number?  A 17  B 21", "A"),
)


def save(user_id: bytes | None, points: int, path: Path) -> int | None:
    if user_id is None:
        return None
    with closing(sqlite3.connect(path, timeout=1)) as db, db:
        db.execute("CREATE TABLE IF NOT EXISTS scores "
                   "(id BLOB PRIMARY KEY, rounds INTEGER, best INTEGER)")
        db.execute("INSERT INTO scores VALUES (?, 1, ?) ON CONFLICT(id) DO UPDATE "
                   "SET rounds=rounds+1, best=max(best, excluded.best)", (user_id, points))
        row = db.execute("SELECT best FROM scores WHERE id=?", (user_id,)).fetchone()
        return int(row[0])


def play(door: Door) -> None:
    score = 0
    for number, (question, answer) in enumerate(QUESTIONS, 1):
        door.println(f"{number}/{len(QUESTIONS)}  {question}  (10 seconds)")
        key = door.read_key(timeout=timedelta(seconds=10))
        if key and key.char and key.char.upper() == answer:
            score += 1
            door.println("Correct!")
        else:
            door.println(f"The answer was {answer}.")
    door.println(f"Score {score}/{len(QUESTIONS)}")
    try:
        best = save(door.user.id, score, Path("trivia.sqlite"))
    except sqlite3.OperationalError as exc:
        if exc.sqlite_errorcode not in (sqlite3.SQLITE_BUSY, sqlite3.SQLITE_LOCKED):
            raise
        door.println("Database busy. Your score was not saved.")
    else:
        door.println("Guest round" if best is None else f"Personal best {best}")


if __name__ == "__main__":
    with Door.from_args(name="Trivia", version="1.0") as door:
        play(door)
