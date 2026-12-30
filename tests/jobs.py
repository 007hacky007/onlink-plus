"""Helpers for the tests of the new jobs, their tools and people."""

import re

from tests.test_fixes import said
from tests.test_improved import NEW_GAME
from tests.test_play import ENTER, LEAVE, play

__all__ = ["numbers", "play_steps", "said"]


def play_steps(folder, steps, before=None, name="jobs"):
    """What the driver reports and the home after it, in a new game or in one that was saved before."""
    return play(folder, name, (ENTER if before else NEW_GAME) + steps + LEAVE, before)


def numbers(line):
    return [float(n) if "." in n else int(n) for n in re.findall(r"-?\d+(?:\.\d+)?", line)]
