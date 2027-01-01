"""The SDR_Tuner, the satellites on the map, and the controls inside a satellite."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitescreens")]
CHECK = "check satellite screen "


def steps(*names):
    return "".join(f"{CHECK}{name}\n" for name in names)


GAMES = {
    "tuner": steps("none", "tuner:1", "tuner:2", "tuner:3", "faint", "weak", "closed", "two")
    + steps("show")
    + "pause 3000\npicture tuner-locking\npause 12000\npicture tuner-locked\n",
    "map": steps("plain")
    + steps("show", "open")
    + "pause 1500\npicture map-large\n"
    + steps("dots")
    + "pause 20000\n"
    + steps("moved", "click", "zoom")
    + "pause 1000\npicture map-zoom\n"
    + steps("speed", "small")
    + "pause 1500\npicture map-small\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("screens")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in GAMES.items()}
    return lambda name: played[name].result()[0]


def test_without_receiver_it_says_so(run):
    assert said(run("tuner"), "check satellite none") == ["No receiver. Rent a pass at a ground station."]


@pytest.mark.parametrize(("version", "seconds"), [(1, 12), (2, 8), (3, 5)])
def test_tuner_locks_after_12_8_5_seconds(run, version, seconds):
    took, name = said(run("tuner"), f"check satellite tuner {version}:")[0].split(" s, ")
    assert seconds <= int(took) <= seconds + 1 and name == "right one"


def test_faint_satellites_need_v2(run):
    """An unlisted one is over the station. v1 does not see it, v2 does, and it has no name until it was locked."""
    assert said(run("tuner"), "check satellite faint") == ["v1 no, v2 unknown signal, v3 unknown signal, then ARGUS"]


def test_signal_at_the_edge_cannot_be_locked(run):
    """Between the radius that it holds and one and a half circles it is seen, but too weak."""
    assert said(run("tuner"), "check satellite weak") == ["seen, too weak"]


def test_closing_it_gives_the_signal_up(run):
    assert said(run("tuner"), "check satellite closed") == ["locked, then nothing"]


def test_only_one_runs(run):
    """A better one takes the place of the old one, a worse one does not start."""
    assert said(run("tuner"), "check satellite two") == ["v1, then v3, then v3, 1 window"]


def test_map_without_tuner_is_as_before(run):
    assert said(run("map"), "check satellite plain") == ["0 satellites, same labels"]


def test_map_shows_the_listed_ones(run):
    assert said(run("map"), "check satellite dots") == ["7 satellites, 0 of them with a fixed label"]


def test_dots_move(run):
    moved, wrong = numbers(said(run("map"), "check satellite moved")[0])
    assert moved >= 6 and wrong == 0  # the button is where the arithmetic says, one can just be leaving the map


def test_click_puts_it_at_the_end_of_the_route(run):
    assert said(run("map"), "check satellite click") == ["added at the end, another one takes its place, again takes it out, 0 labels laid out again"]


def test_zoomed_map_keeps_them_inside(run):
    inside, outside = numbers(said(run("map"), "check satellite zoom")[0])
    assert inside >= 0 and outside == 0


def test_map_is_as_fast_as_before(run):
    """200 pictures of the large map. 10% and two hundredths of a second for each are allowed."""
    before, after = numbers(said(run("map"), "check satellite speed")[0])
    assert after <= before * 1.1 + 400
