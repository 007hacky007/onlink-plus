"""Trap jobs: a client who does not exist, a server that waits. The careful see it, and get the proof out of it."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("traps")]
CHECK = "check target traps "
GAMES = {
    "offer": "".join(f"{CHECK}{step}\n" for step in ("pay:6", "pay:10", "signs:6", "signs:10", "advance", "once", "expires")),
    "job": "".join(f"{CHECK}{step}\n" for step in ("back", "late", "report", "caught", "proof", "days", "listed", "taken", "warning")),
    "others": f"{CHECK}others\n{CHECK}tips\n",
    # With tools that a shop sells to an agent of that rating
    "visit": (
        f"check new agent 6\n{CHECK}visit\nwait useridscreen_proceed\ncheck run Password_Breaker 1\npause 300\nclick useridscreen_code\n"
        "pause 15000\nclick useridscreen_proceed\npause 1500\nclick hud_analyser\nwait analyser_system 2\npause 1500\n"
        + "".join(
            f"check run {tool} 3\npause 300\nclick analyser_system {place}\npause 1500\n"
            for place, tool in enumerate(("Proxy_Bypass", "Firewall_Bypass", "Monitor_Bypass"))
        )
        + "picture trap-server\nclick menuscreentext * = File Server*\npause 1500\npicture trap-files\n"
        f"check run File_Copier 2\npause 300\n{CHECK}pick\npause 6000\nwait filecopier_progress * = Select source*\n"
        f"{CHECK}leave\n"
    ),
    "saved": f"{CHECK}prepare\n{CHECK}show\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("traps")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


@pytest.mark.parametrize("rating", [6, 10])
def test_pays_30_to_50_percent_more(run, rating):
    """300 traps and 300 honest jobs of the kind, for the same difficulty."""
    count, least, mean, most = numbers(said(run("offer"), f"check traps pay:{rating}")[0])
    assert count == 300 and 26 <= least <= 35 and 36 <= mean <= 44 and 45 <= most <= 54


@pytest.mark.parametrize("rating", [6, 10])
def test_two_signs_at_least(run, rating):
    """Before anybody connects: payment, InterNIC, Traceroute, Long_Ear."""
    assert said(run("offer"), f"check traps signs:{rating}") == ["50 jobs: 50 pay too well, 50 without an entry, 50 red, 50 named by Long_Ear, 50 for this rating"]


def test_no_money_before_the_work(run):
    """Whatever the player asks for on the telephone."""
    assert said(run("offer"), "check traps advance") == ["asked 40 times, 0 pay before, 40 answers"]


def test_at_most_one_in_the_list(run):
    assert said(run("offer"), "check traps once") == ["10 affairs, at most 1 in the list, 0 begun meanwhile"]


def test_leaves_the_list_after_10_days(run):
    assert said(run("offer"), "check traps expires") == ["9 days: 1 in the list, running, 11 days: 0 in the list, quiet, server gone, all as before"]


@pytest.mark.parametrize("how", ["back", "late"])
def test_giving_it_back_costs_nothing(run, how):
    """Abandoned, or its time has run out: ratings, opinions, balance, mail."""
    assert said(run("job"), f"check traps {how}") == ["job gone, all as before, 0 mails, quiet"]


def test_never_pays(run):
    """Reported with the right file. Nobody answers."""
    assert said(run("job"), "check traps report") == ["not done, job there, all as before, 0 mails"]


def test_caught(run):
    """The enemy knows the player, and the record has one line. A second time changes nothing."""
    assert said(run("job"), "check traps caught") == [
        "not connected, job gone, opinion -25, 1 entry, fines 0, seizures 0, arrests 0, rating same, server there, 1 mail",
        "not connected, job gone, opinion -25, 1 entry, fines 0, seizures 0, arrests 0, rating same, server there, 1 mail",
    ]


def test_proof_lies_on_the_server(run):
    assert said(run("job"), "check traps proof") == ["1 order, read: names the enemy"]


def test_can_come_back_for_12_days(run):
    assert said(run("job"), "check traps days") == ["11 days: there, 13 days: gone"]


def test_agent_of_that_rating_can_get_it_and_out(run):
    line = said(run("visit"), "check traps leave")[0]
    assert line.startswith("with the order, not caught, trace at ") and numbers(line)[0] < 60


def test_nobody_else_takes_it(run):
    """Six traps of 9 days each, with 20 agents a day and the rival."""
    kept, taken = numbers(said(run("others"), "check traps others")[0])
    assert kept == 6 and taken > 0


def test_rival_gives_no_tip_for_it(run):
    assert said(run("others"), "check traps tips") == ["0 for the trap, no race"]


def test_story_removes_it(run):
    assert said(run("job"), "check traps listed") == ["0 in the list, quiet, server gone, all as before"]
    assert said(run("job"), "check traps taken") == ["job there, quiet, 1 mail, caught: opinion 0, 0 entries"]


def test_warning_speaks_of_jobs(run):
    assert said(run("job"), "check traps warning") == ["1 mail, says it"]


def test_trap_survives_saving(run, tmp_path):
    before = said(run("saved"), "check traps show")
    again = play_steps(tmp_path, f"{CHECK}show\n", run("saved", home=True), "traps-again")[0]
    assert before == ["trap with the player, server there, order there, nobody was caught, running, mail arrives"]
    assert said(again, "check traps show") == before
