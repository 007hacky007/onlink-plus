"""Ten satellites, six stations and seven places without a cable: they are there, and nothing old finds them."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said
from tests.satellites import table

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellites")]
CHECK = "check satellite world "
GAMES = {
    "world": f"{CHECK}list\n{CHECK}passes\n{CHECK}noticed\n{CHECK}quiet\n",
    "draws": f"{CHECK}draws\n",
    "pages": f"{CHECK}pages\n{CHECK}list\n",
}
CONTROLS = {
    "relay": "transponder orbit power memory log",
    "weather": "camera orbit power memory log",
    "communication": "transponder camera orbit power memory log",
    "spy": "camera orbit memory log",
    "lantern": "memory log",
    "numbers": "",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("satellites")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
        reports = {name: game.result() for name, game in played.items()}
    reports["saved"] = play_steps(folder, f"{CHECK}list\n", reports["pages"][1], name="saved")
    return lambda name: reports[name][0]


def rows(run, kind, game="world"):
    return [row.split(";") for row in said(run(game), f"check satellite {kind}")]


def test_ten_satellites(run):
    satellites = rows(run, "satellite")
    assert [s[1] for s in satellites] == ["relay"] * 4 + ["weather"] * 2 + ["communication", "spy", "lantern", "numbers"]
    for slot, kind, listed, controls, _, size, _, internic in satellites:
        assert controls == CONTROLS[kind], slot
        assert listed == ("1" if int(slot) < 7 else "0")
        assert internic == "0"
        low, high = {"relay": (20, 40), "weather": (28, 50), "communication": (51, 64)}.get(kind, (0, 100))
        assert low - 5 <= int(size) <= high + 5, slot  # companies grow
    operators = [s[4] for s in satellites[:7]]
    assert len(set(operators)) == 7 and "Government" not in operators
    assert satellites[7][4] == "Government"
    assert len({s[6] for s in satellites}) == 10


def test_six_stations(run):
    stations = rows(run, "ground")
    assert [s[0] for s in stations] == [row[0] for row in table("SATELLITE_STATIONS")]
    assert all(owner == "Meridian Ground Stations" and internic == "1" for _, owner, internic in stations)


def test_seven_places(run):
    places = rows(run, "place")
    assert sorted(p[0] for p in places) == ["bunker", "platform", "platform", "polar", "polar", "ship", "ship"]
    hidden = sorted(p[0] for p in places if p[1] == "0")
    assert hidden == ["bunker", "platform"]
    for kind, known, ground, security, size, distance, nearest in places:
        assert ground == {"platform": "sea", "ship": "sea", "bunker": "land"}.get(kind, ground)
        assert 28 <= float(distance) <= 42.5 and float(nearest) >= 20
        if kind == "bunker":
            assert int(size) >= 45 and security == "proxy 3 firewall 3 monitor 3 sentry 3"
        else:
            assert 15 <= int(size) <= 55 and "encryption" not in security


def test_every_place_has_passes(run):
    """60 days with SDR_Tuner v1: the longest wait, also without any two satellites, and for those with a camera."""
    for row in said(run("world"), "check satellite passes"):
        assert max(numbers(row)) <= 8
    assert len(said(run("world"), "check satellite passes")) == 7


def test_noticed_hack_changes_the_password(run):
    assert said(run("world"), "check satellite noticed") == ["satellite 1 place 1"]


def test_nobody_fills_them(run):
    """5000 updates of each: no ordinary files, no ordinary visitors."""
    assert said(run("world"), "check satellite quiet") == ["0 files, 0 logs"]


def test_nothing_old_finds_them(run):
    """Jobs, contracts, senders in logs, drawn computers, Traceroute and prototypes."""
    for what, least in {"jobs": 3000, "contracts": 50, "senders": 20000, "computers": 3000, "ways": 100, "prototypes": 300}.items():
        count, found = numbers(said(run("draws"), f"check satellite draws {what}")[0])
        assert count >= least and found == 0, what


def test_all_pages_open(run):
    pages = [row.split(";") for row in said(run("pages"), "check satellite pages")]
    assert len(pages) == 23
    for name, count, opened in pages:
        assert count == opened and int(count) >= 1, name


def test_they_survive_saving(run):
    for kind in "satellite", "ground", "place":
        assert rows(run, kind, "saved") == rows(run, kind, "pages")
