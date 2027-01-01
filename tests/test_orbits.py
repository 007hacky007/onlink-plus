"""Where the satellites are, and that a good pass always comes."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said
from tests.satellites import position

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("orbits")]
CHECK = "check satellite orbits "
MAPS = ["classic", "defcon"]
LISTED = 7


GAMES = {
    "orbits": ("position:638366400", "position:640958459", "dates", "shift", "stations:0", "stations:1"),
    "classic": ("places:0",),
    "defcon": ("places:1",),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("orbits")
    with ThreadPoolExecutor(3) as pool:
        played = [pool.submit(play_steps, folder, "".join(f"{CHECK}{s}\n" for s in steps), name=n) for n, steps in GAMES.items()]
    return [line for game in played for line in game.result()[0]]


@pytest.mark.parametrize("seconds", [638366400, 640958459])
def test_position_follows_from_the_date_alone(run, seconds):
    for slot in range(10):
        x, y = numbers(said(run, f"check satellite position {seconds} {slot}:")[0])
        px, py = position(slot, seconds)
        assert min(abs(x - px), 594 - abs(x - px)) < 0.5 and abs(y - py) < 0.5


def test_date_arithmetic(run):
    """Every 12345 minutes over 30 years, there and back, and against the calendar of the game."""
    assert said(run, "check satellite dates") == ["0 wrong of 1271"]


def test_shifted_orbit_has_no_jump(run):
    most, later, after = numbers(said(run, "check satellite shift")[0])
    assert most <= 1  # units of the map in a second
    assert later == 20 * 60 and after == 0


@pytest.mark.parametrize("which", [0, 1], ids=MAPS)
def test_every_satellite_passes_every_station(run, which):
    """60 days, with the cheapest tuner."""
    rows = [numbers(r) for r in said(run, f"check satellite station {which}")]
    assert len(rows) == 6 * LISTED
    for station, slot, wait, longest, mean in rows:
        assert wait <= 8, (station, slot)
        assert 6.5 <= longest <= 9 and mean >= 5, (station, slot)


@pytest.mark.parametrize("which", [0, 1], ids=MAPS)
def test_every_place_near_a_station_gets_its_pass(run, which):
    """300 points up to 45 units from a station: passes of 4 minutes or more for both ends together.

    With all listed satellites, without any two of them, with those that have a camera, and without any one of these."""
    points, listed, withouttwo, cameras, withoutone, mean = numbers(said(run, f"check satellite places {which}")[0])
    assert points == 300
    assert max(listed, withouttwo, cameras, withoutone) <= 8
    assert 4 <= mean <= 6.5
