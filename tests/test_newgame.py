import shutil
import sqlite3
from concurrent.futures import ThreadPoolExecutor

import pytest
from PIL import Image

from modtools.inputs import workspace
from modtools.link import link_tree
from modtools.run import run_program

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("newgame"),  # one start for all tests
]
SECONDS = 20  # a world is made in under a second, also with five starts side by side
NO_SCREEN = "SDL: Couldn't open X11 display"  # half of the time with an old image, see container/run/start.sh
SAVE = ".uplink-reconnected/users/newsave.db"
OPTIONS = ".uplink-reconnected/options.db"


def start(program, home, out, before=None):
    """One start with a copy of an earlier home directory, or with an empty one."""
    for attempt in range(6):
        used = home.with_name(f"{home.name}{attempt}")
        if before:
            shutil.copytree(before, used)
        result = run_program(
            workspace(), program, out.with_name(f"{out.name}{attempt}"), used, seconds=SECONDS
        )
        if NO_SCREEN not in result.log:
            return result, used
    pytest.fail("the virtual screen did not open six times in a row")


@pytest.fixture(scope="module")
def program(tmp_path_factory):
    path = tmp_path_factory.mktemp("newgame")
    link_tree(workspace(), workspace() / "private/uplink", path / "game")
    return path / "game"


@pytest.fixture(scope="module")
def first_start(program):
    """What the first start with an empty home directory leaves, and that directory."""
    return start(program, program.parent / "home", program.parent / "out")


@pytest.fixture(scope="module")
def later_starts(program, first_start):
    """The next start, and one after a first start that never got as far as its options."""
    _, home = first_start
    unfinished = program.parent / "unfinished"
    shutil.copytree(home, unfinished)
    (unfinished / OPTIONS).unlink()
    with sqlite3.connect(unfinished / SAVE) as database:
        database.execute("UPDATE player SET handle = 'LEFTOVER'")
    with ThreadPoolExecutor(2) as pool:
        second = pool.submit(start, program, home.parent / "second", home.parent / "out-b", home)
        again = pool.submit(
            start, program, home.parent / "again", home.parent / "out-c", unfinished
        )
        return second.result(), again.result()


def ran_well(result):
    assert "Not recovered yet" not in result.log and "Assertion failed" not in result.log
    assert "has encountered an issue" not in result.log
    assert result.exit_code is None  # still running at the end
    return result.log.replace("\r", "\n").splitlines()


def bright(result, left, top, right, bottom):
    """The part of a place in the last picture that is not nearly black."""
    with Image.open(result.pictures[-1]) as picture:
        points = picture.convert("L").crop((left, top, right, bottom)).histogram()
    return sum(points[40:]) / sum(points)


def rows(home, query):
    with sqlite3.connect(home / SAVE) as database:
        return database.execute(query).fetchall()


def test_new_game_is_created(first_start):
    lines = ran_well(first_start[0])
    for text in (
        "Generating companies... 120",
        "Generating sales companies...  10",
        "Generating ISPs... 3",
        "Generating banks... 7",
        "Generating people (male)... 100",
        "Generating people (female)... 100",
        "Generating agents (male)... 40",
        "Generating agents (female)... 10",
        "Generating missions... 20",
    ):
        assert text in lines
    assert any(line.startswith("World generation took ") for line in lines)


def test_first_screen_is_drawn(first_start):
    title, text, button = (78, 60, 135, 82), (58, 120, 830, 225), (300, 460, 340, 480)
    for place in (title, text, button):
        assert bright(first_start[0], *place) > 0.02
    assert bright(first_start[0], 0, 500, 1280, 1000) == 0


def test_world_is_saved(first_start):
    expected = {
        "player": 1,
        "agent": 50,
        "person": 200 + 1 + 6,  # random, reader of lost mail, plot
        # fixed, random, providers, owners of banks, plot, side story, ground stations, one for each person and agent but the reader
        "company": 7 + 120 + 3 + 7 + 4 + 3 + 1 + 256,
        "company-uplink": 2,
        "company-sales": 10,
        "bank": 7 + 1,
        "socialrecord": 256,
    }
    found = {
        name: rows(first_start[1], f'SELECT count(*) FROM "{name}"')[0][0] for name in expected
    }
    assert found == expected


def test_second_start_makes_no_new_world(later_starts):
    lines = ran_well(later_starts[0][0])
    logo, card = (470, 80, 810, 130), (530, 565, 750, 685)
    assert bright(later_starts[0][0], *logo) > 0.05 and bright(later_starts[0][0], *card) > 0.5
    assert not any(line.startswith("World generation took ") for line in lines)


def test_new_game_replaces_an_unfinished_one(later_starts):
    result, home = later_starts[1]
    assert any(line.startswith("World generation took ") for line in ran_well(result))
    assert len(rows(home, "SELECT handle FROM player WHERE handle <> 'LEFTOVER'")) == 1
    assert rows(home, "SELECT count(*) FROM player")[0][0] == 1
    assert rows(home, "SELECT count(*) FROM agent")[0][0] == 50
