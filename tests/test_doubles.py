"""Fake servers: the address in a job can belong to one, Traceroute shows it, and nothing of it stays."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said, sizes

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("doubles")]
CHECK = "check target doubles "
GAMES = {
    "often": "".join(f"{CHECK}{step}\n" for step in ("often:5", "often:6", "text", "names", "servers")),
    "caught": "".join(f"{CHECK}{step}\n" for step in ("steal", "destroy", "plant", "remove", "caught", "breach", "silent", "ordinary")),
    "removed": "".join(f"{CHECK}{step}\n" for step in ("over", "waits", "route", "unlock")) + f"{CHECK}rows\n",
    "trace": (
        f"{CHECK}open\npause 2000\n{CHECK}start\npause 1500\npicture traceroute-way\npause 12000\npicture traceroute\n{CHECK}lines\n"
    ),
    "saved": f"{CHECK}prepare\n{CHECK}show\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("doubles")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


@pytest.mark.parametrize("rating", [5, 6])
def test_one_job_in_six_goes_wrong_as_before(run, rating):
    """3000 jobs. From Skilled on a quarter of what goes wrong is a fake server."""
    jobs, doubles, others = numbers(said(run("often"), f"check doubles often:{rating}")[0])
    assert jobs == 3000 and 0.145 <= (doubles + others) / jobs <= 0.19
    if rating == 5:
        assert doubles == 0
    else:
        assert 0.17 <= doubles / (doubles + others) <= 0.33


def test_name_is_almost_right(run):
    """The job names the right one, with the address of the wrong one."""
    assert said(run("often"), "check doubles text") == [
        "Internal Service Machine: right name, address of the double, real address nowhere",
        "Central Main Frame: right name, address of the double, real address nowhere",
    ]


def test_names_stay_unique(run):
    assert said(run("often"), "check doubles names") == ["real one found by its name, a second double refused"]


def test_traceroute_shows_nothing_red_for_ordinary_servers(run):
    assert said(run("often"), "check doubles servers") == ["0 of 200 look strange, 3 red lines for a double"]


@pytest.mark.parametrize("kind", ["steal", "destroy", "plant", "remove"])
def test_job_can_be_done_on_the_real_server(run, kind):
    """With 20% more, also when the player never went to the double."""
    assert said(run("caught"), f"check doubles {kind}") == ["not done before, done, 120%, 1 letter"]


def test_caught_there_is_harmless(run):
    assert said(run("caught"), "check doubles caught") == [
        "not connected, opinion -10, 2 letters, link to the real one, job there, record 0, fines 0, seizures 0, rating same",
    ]


def test_logs_there_have_no_consequences(run):
    """Whoever looks into them is nobody."""
    assert said(run("caught"), "check doubles breach") == ["after 60 days opinion 0, record 0, fines 0"]


def test_trace_is_silent_for_the_first_half(run):
    line = said(run("caught"), "check doubles silent")[0]
    assert line == "begins at once, No Traces until 50%, then shown"


def test_ordinary_traces_are_shown_as_before(run):
    assert said(run("caught"), "check doubles ordinary") == ["Trace begun"]


def test_removed_when_the_job_is_over(run):
    """Done, given up and out of time."""
    assert said(run("removed"), "check doubles over") == [
        f"{how}: computer gone, place gone, link gone, code gone, index gone" for how in ("done", "given up", "out of time")
    ]


def test_waits_until_the_player_has_left(run):
    assert said(run("removed"), "check doubles waits") == ["connected there, way through it there, open map there, afterwards gone"]


def test_saved_route_over_a_removed_one(run):
    assert said(run("removed"), "check doubles route") == ["2 of 3 places left, opens"]


def test_nothing_is_left_in_the_saved_game(run):
    assert said(run("removed"), "check doubles rows") == ["0 doubles"]
    home = run("removed", home=True)
    text = b"".join(p.read_bytes() for p in home.rglob("neo.db"))
    assert b"Internal Service Machine" not in text and b"Central Main Frame" not in text
    assert sizes(home)[0] > 0


def test_unlocking_mail_names_traceroute(run):
    assert said(run("removed"), "check doubles unlock") == ["Record_Monitor 12000, Traceroute 3500"]


def test_traceroute_shows_it(run):
    """Hop by hop, and three red lines at the end. Nobody notices: no log, no connection."""
    lines = said(run("trace"), "check doubles lines")
    assert len(lines) == 1
    text, rest = lines[0].split(" | ")
    assert re.search(r"InterNIC: no entry\*", text) and re.search(r"Delay: \d+ ms, too short for the distance\*", text) and re.search(r"Looks like [^;]+ Internal Services Machine\*; The address of that one is [\d.]+;", text)
    assert rest == "not connected, 0 new logs"


def test_double_survives_saving(run, tmp_path):
    before = said(run("saved"), "check doubles show")
    again = play_steps(tmp_path, f"{CHECK}show\n", run("saved", home=True), "doubles-again")[0]
    assert re.fullmatch(r"1 double, real one known, computer there, job there", before[0])
    assert said(again, "check doubles show") == before
