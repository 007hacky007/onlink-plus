"""Another agent gets into the player's gateway. A window says so, and cutting the line always helps."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("breakin")]
CHECK = "check target breakin "
GAMES = {
    "course": "".join(
        f"{CHECK}{step}\n"
        for step in ("warning", "online", "time", "steps", "cut", "lost-nuke", "lost-seized", "story", "again")
    ),
    "taken": "".join(
        f"{CHECK}{step}\n"
        for step in ("take-decoy", "take-files", "take-nothing", "take-poor", "open", "free", "owner", "running", "jobs", "list")
    ),
    "window": f"{CHECK}window\npause 3000\npicture intruder\n{CHECK}windowed\n{CHECK}close\npause 3000\n{CHECK}windowed\n{CHECK}press\npause 3000\n{CHECK}windowed\n",
    **{f"quit{step}": f"{CHECK}prepare:{step}\n" for step in (1, 2, 3)},
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("breakin")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def test_mail_names_the_day(run):
    """100 warnings: the attack comes on that day, the day before or the day after."""
    assert said(run("course"), "check breakin warning") == ["100 mails, 0 wrong days, 3 distances, from an ally 1, from a friend 1"]


def test_only_when_not_connected(run):
    assert said(run("course"), "check breakin online") == ["connected warned, then running"]


def test_time_of_an_attack(run):
    """Without any defence, in 1000 of them."""
    assert said(run("course"), "check breakin time") == ["60 to 115 seconds"]


def test_steps_follow_each_other(run):
    """Things are taken at the beginning of the third step. Then there is a trail and a mail with the last address."""
    assert said(run("course"), "check breakin steps") == ["1 2 3 0, taken in 3, trail open, 1 mail with the address, quiet"]


def test_cut_line_costs_12_hours_of_connecting_only(run):
    assert said(run("course"), "check breakin cut") == [
        "nobody there: refused",
        "nothing taken, trail closed, quiet, connected no yes, mail and programs work",
    ]


@pytest.mark.parametrize("how", ["nuke", "seized"])
def test_gateway_lost_during_it(run, how):
    assert said(run("course"), f"check breakin lost-{how}") == ["nobody, quiet, trail closed, line open"]


def test_story_sends_them_away(run):
    assert said(run("course"), "check breakin story") == ["nobody, quiet, nothing taken, line open"]


def test_visits_of_30_days_are_remembered(run):
    assert said(run("course"), "check breakin again") == ["2 visits: cut, files, after 31 days 0"]


@pytest.mark.parametrize(
    "has, takes",
    [("decoy", "decoy, all stays"), ("files", "files 2, all stays"), ("nothing", "program 1, one is gone"), ("poor", "nothing, a note")],
)
def test_what_is_taken(run, has, takes):
    assert said(run("taken"), f"check breakin take-{has}") == [takes]


def test_files_of_open_jobs_are_not_touched(run):
    assert said(run("taken"), "check breakin open") == ["with the job program, without it files"]


def test_thieves_go_home(run):
    """Who stays connected for ever is never hired again."""
    assert said(run("taken"), "check breakin free") == ["0 of 20 are still connected"]


def test_company_learns_who_has_its_files(run):
    """Once for each company, however many files of it there are. A proof is no stolen file."""
    assert said(run("taken"), "check breakin owner") == ["-10, proof ignored"]


def test_only_programs_of_the_list(run):
    """1000 thefts from an agent with every program of the shop and with those that no shop sells."""
    assert said(run("taken"), "check breakin list") == ["0 wrong, 0 too expensive, 0 not in the shop"]


def test_running_program_is_not_deleted(run):
    assert said(run("taken"), "check breakin running") == ["running nothing, closed program"]


def test_every_job_can_still_be_done(run):
    """50 break-ins later all tools for the jobs in the list are there."""
    assert said(run("taken"), "check breakin jobs") == ["0 tools missing of 40 or more"]


def test_window_comes_by_itself(run):
    """It cannot be closed while somebody is there, and it is gone when they are."""
    assert said(run("window"), "check breakin windowed") == ["window, normal speed", "window, normal speed", "no window, line cut"]


@pytest.mark.parametrize("step", [1, 2, 3])
def test_quitting_in_the_middle_counts_as_cut(run, step, tmp_path):
    assert numbers(said(run(f"quit{step}"), "check breakin prepare")[0]) == [step]
    again = play_steps(tmp_path, f"pause 3000\n{CHECK}show\n", run(f"quit{step}", home=True), "breakin-again")[0]
    assert said(again, "check breakin show") == ["nobody, line cut, 1 visits, trail closed"]
