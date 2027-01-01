"""Money from a bank stays where it is when both entries of the transfer are gone, as in Uplink."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import said
from tests.test_improved import NEW_GAME
from tests.test_play import play

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("bank")]
OVER = "pause 500\nquit\n"
MONTH = "date 30\npause 4000\ncheck address bank later\n"
GAMES = {"clean": "check address bank clean\n" + MONTH * 2, "careless": "check address bank careless\n"}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("bank")
    with ThreadPoolExecutor(2) as pool:
        played = {name: pool.submit(play, folder, name, NEW_GAME + steps + OVER) for name, steps in GAMES.items()}
    return lambda name: said(played[name].result()[0], "check address bank")


def test_money_stays_for_two_months(run):
    clean, victim, *later = run("clean")
    assert (clean, victim) == ("clean: mine 30000, goes on", "victim 70000")
    assert later[::2] == ["later: mine 30000, goes on"] * 2
    # Strangers send each other money now and then, but what was stolen does not come back
    assert len(later) == 4 and "victim 100000" not in later


def test_entry_that_is_left_ends_the_game(run):
    assert run("careless")[0].endswith("game over")
