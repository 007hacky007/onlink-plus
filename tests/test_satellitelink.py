"""The way to a satellite: a rented pass, the rule of the route, the clock, and what happens when it sets."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitelink")]
CHECK = "check satellite link "
REFUSED = {
    "place": "No cable. Reached by satellite.",
    "hop": "A satellite is the last place of a route.",
    "norent": "You have not rented this pass.",
    "nolock": "No signal. Lock it with the SDR_Tuner.",
    "between": "No receiver. Rent a pass at a ground station, or use your own dish.",
    "saved": "No cable. Reached by satellite.",
}
GAMES = {
    "refused": "".join(f"{CHECK}refuse:{what}\n" for what in REFUSED) + f"{CHECK}chaos\n{CHECK}map\n{CHECK}unlisted\n{CHECK}poor\n",
    "visit": "".join(f"{CHECK}{s}\n" for s in ("rent", "cut:1", "cut:2", "cut:3", "close", "place", "hop", "affair", "without")),
    "clock": f"{CHECK}timetable\npause 1500\npicture timetable\n"
    + "".join(f"{CHECK}clock:{speed}\npause 8000\n{CHECK}time:{speed}\n" for speed in (2, 3)),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("link")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name: played[name].result()[0]


@pytest.mark.parametrize("what", REFUSED)
def test_route_is_refused(run, what):
    """In the words of the design. Nothing is logged, and the route stays so that it can be changed."""
    assert said(run("refused"), f"check satellite refused {what}:") == [f"{REFUSED[what]};closed;0 new logs;route stays"]


def test_random_route_never_takes_one(run):
    assert said(run("refused"), "check satellite chaos") == ["0 of 17 can be a hop"]


def test_map_says_why(run):
    """A place cannot be added on the map, and nothing behind a satellite."""
    assert said(run("refused"), "check satellite map") == [
        "place: No cable. Reached by satellite.",
        "behind: A satellite is the last place of a route.",
    ]


def test_only_listed_satellites_can_be_rented(run):
    assert said(run("refused"), "check satellite unlisted") == ["0 of 18 rented, 0 credits"]


def test_rent_needs_money(run):
    assert said(run("refused"), "check satellite poor") == ["not rented, 499 credits left"]


def test_rent_a_pass_and_connect(run):
    """500 c, then hop, station, satellite: a log at each of them."""
    assert said(run("visit"), "check satellite rent") == ["500 credits;twice is not possible;open;login page;logs: hop 1 station 1 satellite 1"]


@pytest.mark.parametrize(("version", "radius"), [(1, 60), (2, 67.5), (3, 75)])
def test_line_is_cut_when_the_circle_leaves(run, version, radius):
    warned, far, page, trace = said(run("visit"), f"check satellite cut {version}:")[0].split(";")
    assert warned == "warned at 60 s"
    assert radius <= float(far) <= radius + 0.5  # a second later at most
    assert page == "Loss of signal" and trace == "no trace"


def test_closing_the_tuner_cuts(run):
    assert said(run("visit"), "check satellite close") == ["Loss of signal"]


def test_line_goes_on_to_a_place(run):
    """The place sees the satellite, the satellite logs a bounce, and hanging up leaves the old route."""
    assert said(run("visit"), "check satellite place") == ["open;login page;from the satellite;bounce logged;route ends with the satellite"]


def test_hop_keeps_line_and_trace(run):
    assert said(run("visit"), "check satellite hop") == [
        "without login: no",
        "without rent: no",
        "with both: yes;same place;trace goes on;1 log up there;route says the new one",
    ]


def test_no_affair_during_a_pass(run):
    assert said(run("visit"), "check satellite affair") == ["without 0, during the pass 1, after it 0"]


@pytest.mark.parametrize("speed", [2, 3])
def test_clock_stops_one_minute_before(run, speed):
    left, now = numbers(said(run("clock"), f"check satellite time {speed}:")[0])
    assert 45 <= left <= 60 and now == 1


def test_clock_has_nothing_to_do_without_a_rent(run):
    """Then the clock of 1.3 runs: no stop is asked for, before a rent and when it is over."""
    assert said(run("visit"), "check satellite without") == ["before 0, rented 1, over 0"]


def test_timetable(run):
    """The same passes as the arithmetic says, in order, each with the places that it reaches."""
    rows = [r.split(";") for r in said(run("clock"), "check satellite timetable")]
    assert len(rows) == 10
    starts = [int(r[1]) for r in rows]
    assert starts == sorted(starts)
    assert all(int(r[1]) < int(r[2]) for r in rows)
    assert any(r[3] for r in rows)
