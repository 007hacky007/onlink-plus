"""Somebody is paid to make the player look guilty: a line in the criminal record, or a log on a server of a friend."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("framing")]
CHECK = "check target framing "
TOOLS = ["Password_Breaker", "Proxy_Bypass", "VDPIN_Cracker", "Log_Deleter"]
BALANCES = [(100, 10), (30000, 3000), (900000, 5000), (0, 0), (-50, 0)]
WAYS = ["delete", "modify", "mimic"]
GAMES = {
    "entry": "".join(f"{CHECK}{step}\n" for step in ("tools", "words", "told-0", "told-1", "solved", "early"))
    + "".join(f"{CHECK}late:{balance}\n" for balance, _ in BALANCES)
    + f"{CHECK}split\n",
    "log": "".join(f"{CHECK}log-{way}\n" for way in WAYS) + f"{CHECK}log-late\n{CHECK}log-police\n{CHECK}story\n",
    "monitor": "".join(f"{CHECK}{step}\n" for step in ("rights", "own", "days", "hack", "unlock")),
    "saved": f"{CHECK}prepare\n{CHECK}show\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("framing")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def test_only_with_the_tools(run):
    """Whoever could not repair it is left alone. With all four it is possible."""
    assert said(run("entry"), "check framing tools") == [f"without {tool} impossible" for tool in TOOLS] + ["with all possible"]


def test_entry_can_never_lead_to_an_arrest(run):
    """An arrest takes the word parole. No entry is there twice, and none is the one that the game itself writes."""
    assert said(run("entry"), "check framing words") == ["200 entries, 4 kinds, 0 with parole, 0 of the game, 0 twice"]


def test_entry_without_monitor(run):
    """An acquaintance writes after two days, and four are left."""
    assert said(run("entry"), "check framing told-0") == ["told after 2 days, 4 days left, entry named, no address"]


def test_entry_with_monitor(run):
    assert said(run("entry"), "check framing told-1") == ["told after 0 days, 6 days left, entry named, first address"]


def test_removing_it_in_time_costs_nothing(run):
    """With the button of the database, as the player does it. The trail stays open."""
    assert said(run("entry"), "check framing solved") == ["0 credits, quiet, trail open"]


def test_solved_before_the_mail(run):
    assert said(run("entry"), "check framing early") == ["0 mails, quiet"]


@pytest.mark.parametrize("balance, cost", BALANCES)
def test_too_late_costs_a_tenth(run, balance, cost):
    """Never a job that has to be paid, because an unpaid fine costs the gateway. The line stays in the record."""
    assert said(run("entry"), f"check framing late:{balance}") == [f"{cost} credits, 0 jobs, 0 seizures, entry stays, quiet"]


def test_penalty_never_overdraws_the_account_that_pays(run):
    """30100 credits in all, 100 of them in the account that pays: an overdraft becomes a fine, and that can cost the gateway."""
    assert said(run("entry"), "check framing split") == ["100 credits, 0 jobs, 0 seizures, entry stays, quiet"]


@pytest.mark.parametrize("way", WAYS)
def test_false_log_can_be_solved(run, way):
    assert said(run("log"), f"check framing log-{way}") == ["told at once, then quiet, opinion 0, 0 mails"]


def test_false_log_too_late(run):
    line = said(run("log"), "check framing log-late")[0]
    company, *partners = numbers(line)
    assert company == -25 and partners and set(partners) == {-10}


def test_false_log_never_reaches_the_police(run):
    """The usual search for suspicious logs goes on for the whole time, and nothing changes before the last day."""
    assert said(run("log"), "check framing log-police") == ["0 jobs, 0 news, 0 hacks, opinion 0"]


def test_story_takes_it_back(run):
    assert said(run("log"), "check framing story") == ["entry gone, 0 credits", "log gone, opinion 0"]


def test_monitor_needs_the_right_to_write(run):
    assert said(run("monitor"), "check framing rights") == [
        "elsewhere refused",
        "readonly refused",
        "readwrite watching, program stays, 1 row in PC Control",
    ]


def test_own_changes_make_no_alarm(run):
    assert said(run("monitor"), "check framing own") == ["0 mails, watching"]


@pytest.mark.parametrize("why", ["days", "hack"])
def test_monitor_stops_and_says_so_once(run, why):
    """After 90 days, or when a hack is noticed on the database."""
    assert said(run("monitor"), f"check framing {why}") == ["before watching, then stopped, 1 mail"]


def test_unlocking_mail_and_10_days(run):
    """It names the program with its price in the shop."""
    assert said(run("monitor"), "check framing unlock") == ["1 mail, Record_Monitor 12000, day 9 locked, day 10 open"]


def test_framing_survives_saving(run, tmp_path):
    before = said(run("saved"), "check framing show")
    again = play_steps(tmp_path, f"{CHECK}show\n", run("saved", home=True), "framing-again")[0]
    assert before and "entry;" in before[0] and "watching;" in before[0]
    assert said(again, "check framing show") == before
