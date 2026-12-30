"""How the game treats its files when something goes wrong in the middle."""

import shutil
import sqlite3
from pathlib import Path

import pytest

from modtools.inputs import workspace
from modtools.link import link_tree
from modtools.run import run_program

pytestmark = [pytest.mark.container, pytest.mark.inputs]


def run_instead(tmp_path, fixture, define=""):
    """Run the game's code from another start than its own, in the sealed container."""
    tree, src = tmp_path / "tree", tmp_path / "tree/uplink/src"
    shutil.copytree(workspace() / "private/uplink", tree, ignore=shutil.ignore_patterns(".git"))
    start = (src / "uplink.cpp").read_text(encoding="latin-1")
    assert start.count("int main (") == 1
    (src / "uplink.cpp").write_text(start.replace("int main (", "int unused ("), encoding="latin-1")
    text = (Path(__file__).parent / "fixtures" / fixture).read_text()
    (src / fixture).write_text(f"#define {define}\n{text}" if define else text)
    link_tree(workspace(), tree, tmp_path / "program")
    out, home = tmp_path / "out", tmp_path / "home"
    return run_program(workspace(), tmp_path / "program", out, home, seconds=20)


@pytest.mark.parametrize("define", ["", "REMOVE"])
def test_change_to_a_closed_database_lists_the_open_ones(tmp_path, define):
    result = run_instead(tmp_path, "closed_database.cpp", define)
    warning = "Index used : 7\nIndex available :\n0 : /home/player/first\n2 : /home/player/third\n"
    assert warning + "\n====" in result.log
    assert "Couldn't save changes for object" in result.log
    assert result.log.endswith("the program goes on\n") and result.exit_code == 0


def test_a_crash_while_saving_leaves_the_last_save(tmp_path):
    result = run_instead(tmp_path, "crash_while_saving.cpp")
    assert result.exit_code == 3 and "the program stops" in result.log
    with sqlite3.connect(tmp_path / "home/save.db") as database:
        assert database.execute("PRAGMA integrity_check").fetchall() == [("ok",)]
        assert database.execute("SELECT substr(body, 1, 1), count(*) FROM message GROUP BY 1").fetchall() == [("a", 3000)]


def test_a_deleted_profile_leaves_no_half_written_save(tmp_path):
    result = run_instead(tmp_path, "retire_profile.cpp")
    assert "profile 0, journal 0" in result.log
