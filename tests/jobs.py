"""Helpers for the tests of the new jobs, their tools and people."""

import re

import pytest

from modtools.inputs import workspace
from tests.test_fixes import said
from tests.test_improved import NEW_GAME
from tests.test_play import ENTER, LEAVE, play

__all__ = ["numbers", "old_save", "play_steps", "said"]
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
