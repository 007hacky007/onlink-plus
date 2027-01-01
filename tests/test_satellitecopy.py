"""Copying over a satellite takes time and keeps what has arrived. Everywhere else it is as it was."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitecopy")]
CHECK = "check satellite copy "
TOOLS = ("File_Copier", "File_Catalogue", "Magpie")


def steps(*names):
    return "".join(f"{CHECK}{name}\n" for name in names)


GAMES = {
    "speed": steps("speed", "booster", "two", "clock"),
    "parts": steps("ticks", *(f"part:{tool}" for tool in TOOLS), *(f"full:{tool}" for tool in TOOLS), "up", "loaded", "old", "most"),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("copy")
    with ThreadPoolExecutor(2) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in GAMES.items()}
    return lambda name: played[name].result()[0]


def test_ordinary_copies_take_the_same_ticks(run):
    """Measured with the program of 1.3: File Copier v1 to v3, Catalogue and Magpie, at a bandwidth of 1."""
    assert said(run("parts"), "check satellite ticks") == ["271 272 137 136 202, bandwidth 1"]


def test_6_gq_take_about_90_seconds(run):
    """On the middle one of all passes of three days, from a station to a place. The dish is twice as fast, the array three times."""
    station, dish, array, _best, _edge = numbers(said(run("speed"), "check satellite speed")[0])
    assert 70 <= station <= 125
    assert abs(dish - station / 2) <= 3 and abs(array - station / 3) <= 3


def test_speed_falls_to_a_third_at_the_edge(run):
    assert numbers(said(run("speed"), "check satellite speed")[0])[3:] == [100, 33]


def test_booster(run):
    assert said(run("speed"), "check satellite booster") == ["x1.25 x1.50 x1.80, closed x1.00"]


def test_two_copiers_share_the_link(run):
    """Together they get what the line has carried, not each of them."""
    both, carried = numbers(said(run("speed"), "check satellite two")[0])
    assert both == 2 and 12000 <= carried <= 12250


def test_fast_clock_counts_only_the_pass(run):
    """With steps of 5 seconds it carries as much as with steps of one, and a jump over the end brings nothing."""
    slow, fast, jump = numbers(said(run("speed"), "check satellite clock")[0])
    assert slow > 3000 and abs(slow - fast) <= slow * 0.03 and jump == 0


@pytest.mark.parametrize("tool", TOOLS)
def test_part_is_kept_and_goes_on(run, tool):
    first, second, carried, there = numbers(said(run("parts"), f"check satellite part {tool}:")[0])
    assert 10 <= first <= 60 and second >= first
    assert 6000 <= carried <= 6250 and there == 1


@pytest.mark.parametrize("tool", TOOLS)
def test_full_memory_keeps_the_part(run, tool):
    assert said(run("parts"), f"check satellite full {tool}:") == ["part stays, then at once"]


def test_what_goes_up_takes_time_as_well(run):
    """Also when the File Copier has read the file before the line was open."""
    copier, catalogue = numbers(said(run("parts"), "check satellite up")[0])
    assert copier >= 20 and catalogue >= 20


def test_part_is_saved(run):
    assert said(run("parts"), "check satellite loaded") == ["the same parts"]


def test_part_is_gone_after_7_days(run):
    assert said(run("parts"), "check satellite old") == ["6 days: there, 8 days: gone"]


def test_not_more_than_40_parts(run):
    assert said(run("parts"), "check satellite most") == ["40"]
