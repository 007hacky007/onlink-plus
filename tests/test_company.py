"""The company Iron Meridian, which had another name in older versions."""

import sqlite3

import pytest

from tests.jobs import old_save, play_steps  # noqa: F401
from tests.test_play import USERS

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("company")]
OLD, NEW = "Ferrous Moon", "Iron Meridian"


def places(file, text):
    """In which columns of a saved game the text stands, and how often."""
    found = {}
    with sqlite3.connect(file) as database:
        for (table,) in database.execute("SELECT name FROM sqlite_master WHERE type = 'table'").fetchall():
            for column in [row[1] for row in database.execute(f'PRAGMA table_info("{table}")')]:
                query = f'SELECT count(*) FROM "{table}" WHERE instr("{column}", ?) > 0'
                if count := database.execute(query, (text,)).fetchone()[0]:
                    found[table, column] = count
    return found


def test_new_world_has_only_the_new_name(tmp_path):
    _, home = play_steps(tmp_path, "pause 500\n")
    save = home / USERS / "neo.db"
    assert places(save, OLD) == places(save, "ferrousmoon") == {}
    assert places(save, NEW)["company", "name"] == 1 and places(save, NEW)["computer", "companyname"] > 20


def test_old_game_gets_the_new_name_and_keeps_a_copy(tmp_path, old_save):  # noqa: F811
    before = places(old_save / USERS / "neo.db", OLD)
    assert before["company", "name"] == 1 and before["computer", "name"] > 20
    _, home = play_steps(tmp_path, "pause 500\n", old_save)
    save = home / USERS / "neo.db"
    assert places(save, OLD) == places(save, "ferrousmoon") == {}
    after = places(save, NEW)
    for place in (("company", "name"), ("computer", "name"), ("computer", "companyname"), ("dnsrecord", "owner")):
        assert after[place] == before[place], place
    assert places(home / USERS / "neo.db.bak", OLD) == before
