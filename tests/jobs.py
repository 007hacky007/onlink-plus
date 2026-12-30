"""Helpers for the tests of the new jobs, their tools and people."""

import re
import sqlite3

import pytest

from modtools.inputs import workspace
from tests.test_fixes import said
from tests.test_improved import NEW_GAME
from tests.test_play import ENTER, LEAVE, USERS, play

__all__ = ["numbers", "old_save", "play_steps", "said", "sizes"]
OLD_SAVE = workspace() / "private/saves/1.0"


@pytest.fixture(scope="session")
def old_save():
    """The home of an agent who has played version 1.0."""
    if not OLD_SAVE.is_dir():
        pytest.skip("no save of 1.0")
    return OLD_SAVE


def play_steps(folder, steps, before=None, name="jobs"):
    """What the driver reports and the home after it, in a new game or in one that was saved before."""
    return play(folder, name, (ENTER if before else NEW_GAME) + steps + LEAVE, before)


def numbers(line):
    return [float(n) if "." in n else int(n) for n in re.findall(r"-?\d+(?:\.\d+)?", line)]


def sizes(home, name="neo"):
    """Bytes of the saved game, and rows and bytes of each of its tables."""
    file = home / USERS / f"{name}.db"
    with sqlite3.connect(file) as database:
        tables = [t for (t,) in database.execute("SELECT name FROM sqlite_master WHERE type = 'table'")]
        used = dict(database.execute("SELECT name, sum(pgsize) FROM dbstat GROUP BY name"))
        rows = {t: database.execute(f'SELECT count(*) FROM "{t}"').fetchone()[0] for t in tables}
    return file.stat().st_size, {t: (rows[t], used.get(t, 0)) for t in tables}
