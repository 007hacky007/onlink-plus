"""The diary of a playthrough: written only when its folder is there, and it never changes the game."""

import re
import sqlite3

import pytest

from modtools.run import FOLDER, MARKER
from tests.test_improved import NEW_GAME
from tests.test_play import ENTER, LEAVE, play

pytestmark = [pytest.mark.container, pytest.mark.inputs]
LINE = re.compile(r"^(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d) \| +(\d+) min \| ([a-z ]+?) *\| (.+)$")
STEPS = """
check world diary jobs
check world diary note
click notepad_name
type Too hard
click notepad_body box
type This was unfair
click notepad_send
check world diary days
"""


def home_with(folder, diary):
    home = folder / f"before-{diary}"
    (home / FOLDER).mkdir(parents=True)
    (home / MARKER).touch()
    if diary:
        (home / FOLDER / "diary").mkdir()
    return home


@pytest.fixture(scope="module")
def written(tmp_path_factory):
    folder = tmp_path_factory.mktemp("diary")
    _, home = play(folder, "with", NEW_GAME + STEPS + LEAVE, home_with(folder, True))
    first = (home / FOLDER / "diary/neo.txt").read_text()
    _, home = play(folder, "again", ENTER + LEAVE, home)
    return home / FOLDER / "diary", first


def entries(text):
    found = [LINE.match(line) for line in text.splitlines()]
    assert all(found), [line for line in text.splitlines() if not LINE.match(line)][:3]
    return [(m[1], m[3], m[4]) for m in found]


def test_every_kind_of_event_is_written(written):
    lines = entries(written[1])
    kinds = {kind for _, kind, _ in lines}
    assert kinds >= {"start", "job taken", "job done", "job failed", "money", "visit", "mail", "opinion", "rating",
                     "day", "noticed", "strike", "note", "copy"}, kinds
    dates = [date for date, _, _ in lines]
    assert dates == sorted(dates)


def test_lines_say_what_is_needed(written):
    said = {}
    for _, kind, text in entries(written[1]):
        said.setdefault(kind, text)
    assert re.match(r"Uplink: Reconnected \d", said["start"])
    assert re.search(r"\d+c after completion, difficulty \d+, for .+, due \d{4}-", said["job taken"])
    assert re.match(r"-?\d+c .+, balance -?\d+c$", said["money"])
    assert re.search(r", \d+ hops, \d+ s, (no trace|trace \d+%)", said["visit"])
    assert re.search(r" [+-]\d+ = -?\d+$", said["opinion"])
    assert "Too hard: This was unfair" in said["note"]


def test_diary_has_no_passwords(written):
    assert "trinity" not in written[1]


def test_next_session_goes_on_in_the_same_file(written):
    text = (written[0] / "neo.txt").read_text()
    assert text.startswith(written[1]) and [kind for _, kind, _ in entries(text)].count("start") == 2


def test_copies_of_the_agent_can_be_opened(written):
    copies = sorted(written[0].glob("neo-*.db"))
    assert 2 <= len(copies) <= 5
    for file in copies:
        with sqlite3.connect(file) as database:
            assert database.execute("PRAGMA integrity_check").fetchone() == ("ok",)
            assert database.execute("SELECT count(*) FROM company").fetchone()[0] > 50


def test_nothing_is_written_without_the_folder(tmp_path):
    _, home = play(tmp_path, "without", NEW_GAME + "check world diary jobs\n" + LEAVE, home_with(tmp_path, False))
    assert not (home / FOLDER / "diary").exists()
