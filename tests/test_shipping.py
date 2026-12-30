"""Token locks, the Token Cloner, the freight database and the jobs with consignments.

Checks that do not disturb each other share a game, and the games run side by side.
"""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("shipping")]


def clone(version):
    """Aim the tool at the lock of a computer and wait until it opens."""
    return f"""
check new token lock
check run Token_Cloner {version}
pause 500
click tokenscreen_code
wait tokencloner_progress * = Finished*
check new token state
click tokencloner_close *
"""


GAMES = {
    "clone": "check give Token_Cloner 1\ncheck new token codes\n" + clone(1) + clone(2) + clone(3) + "check shop\n",
    "early": "check new token early\ncheck new token traced\ncheck run Token_Cloner 1\npause 500\ncheck trace\n"
             "click tokenscreen_code\npause 1500\ncheck trace\ncheck new token leave\n",
    "keep": "check new token lock\ncheck run Token_Cloner 1\npause 500\nclick tokenscreen_code\npause 12000\n"
            "check new token leave\npause 500\ncheck new token state\n",
}


@pytest.fixture(scope="module")
def games(tmp_path_factory):
    folder = tmp_path_factory.mktemp("shipping")
    with ThreadPoolExecutor(3) as pool:
        yield {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}


def test_code_is_the_same_for_five_seconds_and_then_another(games):
    same, changed, tried, digits, other = numbers(said(games["clone"].result()[0], "check codes")[0])
    assert (same, changed, tried, digits, other) == (5, 2000, 2000, 6, 1)


def test_cloner_opens_the_lock_after_enough_codes(games):
    states = [numbers(line) for line in said(games["clone"].result()[0], "check token")]
    assert [heard for heard, _, _ in states] == [5, 4, 3]
    for heard, is_open, seconds in states:
        assert is_open == 1 and 5 * (heard - 1) <= seconds <= 5 * heard + 3


def test_one_code_less_is_a_gamble(games):
    opened, tried, kept = numbers(said(games["early"].result()[0], "check early")[0])
    assert tried == 400 and 160 <= opened <= 240
    assert kept == 0  # the codes are lost when it goes wrong


def test_monitor_notices_the_cloner(games):
    before, after = said(games["early"].result()[0], "check trace")
    assert before.startswith("sleeps") and after.startswith("runs")


def test_codes_last_over_a_saved_game_but_not_two_days(games, tmp_path):
    report, home = games["keep"].result()
    heard = numbers(said(report, "check token")[0])[0]
    assert heard in (2, 3)
    report, _ = play_steps(tmp_path, "check new token state\ndate 2\npause 500\ncheck new token state\n", home)
    assert [numbers(line)[0] for line in said(report, "check token")] == [heard, 0]
