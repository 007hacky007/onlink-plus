"""Companies learn: three noticed hacks in a month, and for three weeks their computers are harder to get into."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("alerts")]
CHECK = "check target alerts "
GAMES = {
    "begin": "".join(f"{CHECK}{step}\n" for step in ("two", "slow", "three", "visit", "novice", "careful", "most", "waits", "inside", "none")),
    "levels": "".join(f"{CHECK}{step}\n" for step in ("levels", "best", "tech")),
    "visits": f"{CHECK}visits\n{CHECK}night\n{CHECK}share\n{CHECK}page\npause 1500\nclick BBmessage 0\npause 3000\ntext bbs_details\npicture alert\n",
    "saved": f"{CHECK}prepare\n{CHECK}show\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("alerts")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def test_three_noticed_hacks_in_30_days(run):
    assert said(run("begin"), "check alerts two") == ["off"]
    assert said(run("begin"), "check alerts slow") == ["off"]
    assert said(run("begin"), "check alerts three") == ["on, 20 days: on, 22 days: off, next day: off"]


def test_one_visit_counts_once(run):
    """Four logs on two computers of the company."""
    assert said(run("begin"), "check alerts visit") == ["1 hack, off"]


def test_not_before_skilled(run):
    assert said(run("begin"), "check alerts novice") == ["off"]


def test_clean_agent_never_causes_one(run):
    """A visit every second day for 60 days. The same without cleaning shows that somebody looks."""
    clean, dirty = numbers(said(run("begin"), "check alerts careful")[0])
    assert clean == 0 and dirty >= 1


def test_at_most_three_companies(run):
    assert said(run("begin"), "check alerts most") == ["3 of 5"]


def test_target_of_an_open_job_waits(run):
    assert said(run("begin"), "check alerts waits") == ["with the job: off, afterwards: on"]


def test_nothing_changes_while_the_player_is_inside(run):
    assert said(run("begin"), "check alerts inside") == ["inside: off, afterwards: on"]


def test_who_takes_no_part(run):
    """Bank, government, Uplink, a database and a company of a story."""
    assert said(run("begin"), "check alerts none") == ["0 of 5"]


def test_everything_is_as_before_afterwards(run):
    """20 companies. What has got better by itself meanwhile stays better."""
    companies, systems, raised, wrong, kept, tried = numbers(said(run("levels"), "check alerts levels")[0])
    assert companies == 20 and systems > 40 and raised > 30 and wrong == 0 and kept == tried == 20


def test_never_above_level_5(run):
    assert said(run("levels"), "check alerts best") == ["4 to 5, 5 to 5, better meanwhile 5, afterwards 5 and 5"]


def test_world_does_not_get_better_by_alerts(run):
    assert said(run("levels"), "check alerts tech") == ["tech as before, system one better"]


def test_administrator_comes_in_one_of_three(run):
    on, off = numbers(said(run("visits"), "check alerts visits")[0])
    assert 0.28 * 300 <= on <= 0.39 * 300 and off == 0
    assert said(run("visits"), "check alerts night") == ["without Night_Shift: comes, with it: stays away"]


def test_seven_of_ten_jobs_are_not_on_alert(run):
    jobs, alert = numbers(said(run("visits"), "check alerts share")[0])
    assert jobs == 400 and alert <= 0.3 * jobs


def test_page_says_it_and_pays_10_percent_more(run):
    stranger, friend = said(run("visits"), "check alerts page")
    assert stranger == "stranger: 10 percent" and friend == "friend: 25 percent"
    assert re.search(r"The target is on alert\.", said(run("visits"), "text bbs_details =")[0])


def test_alert_survives_saving(run, tmp_path):
    before = said(run("saved"), "check alerts show")
    again = play_steps(tmp_path, f"{CHECK}show\n{CHECK}over\n", run("saved", home=True), "alerts-again")[0]
    assert re.fullmatch(r"1 on alert, 2 other hacks, [1-9]\d* systems raised", before[0])
    assert said(again, "check alerts show") == before
    assert said(again, "check alerts over") == ["0 on alert, 0 systems raised"]
