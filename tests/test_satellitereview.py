"""What a review of version 1.4 has found.  Each check plays what goes wrong there."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitereview")]
CHECK = "check satellite review "


def steps(*names):
    return "".join(f"{CHECK}{name}\n" for name in names)


GAMES = {
    "line": steps("fast:2", "fast:3", "recording", "pause", "saved", "gone", "better"),
    "shop": steps("poor", "second", "marks", "tracker:1", "tracker:2", "tracker:3", "tracker:4"),
    "world": steps("known", "joblink", "hint", "expire", "keyhome", "packed", "police"),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("review")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in GAMES.items()}
    return lambda name: played[name].result()[0]


def test_police_jobs_go_with_the_satellite(run):
    """A job to trace a hacker named a satellite that had burned up, and the game stopped."""
    assert said(run("world"), "check review police") == ["before 1 1 1, after 0 0 0, 1 mail, arrest without it"]


@pytest.mark.parametrize("speed", [2, 3])
def test_fast_clock_takes_nothing_from_a_pass(run, speed):
    normal, fast, cut = numbers(said(run("line"), f"check review fast {speed}:")[0])
    assert normal > 5000 and 0.9 * normal <= fast <= 1.05 * normal and cut == 1


def test_recording_at_fast_speed_is_complete(run):
    assert said(run("line"), "check review recording") == ["complete"]


def test_closing_the_tuner_during_a_pause_ends_the_lock(run):
    assert said(run("line"), "check review pause") == ["no lock, line cut"]


def test_saved_route_to_a_satellite_does_not_block_other_links(run):
    assert said(run("line"), "check review saved") == ["InterNIC is open, 3 places"]


def test_reason_when_the_dish_is_gone(run):
    assert said(run("line"), "check review gone") == ["Your dish is not there any more."]


def test_better_tuner_without_memory_leaves_the_line(run):
    assert said(run("line"), "check review better") == ["v1 is still running, locked"]


def test_dish_can_be_moved_with_little_money(run):
    assert said(run("shop"), "check review poor") == ["cities, then 2000 credits"]


def test_array_is_moved_and_no_second_dish_sold(run):
    assert said(run("shop"), "check review second") == ["cities, then 2000 credits, 1 device"]


def test_marks_do_not_use_up_rents(run):
    assert said(run("shop"), "check review marks") == ["12 marked, rented, 12 in all, burned: This satellite is not there any more."]


def test_tracker_shows_a_trace_to_the_dish(run):
    captions = [said(run("shop"), f"check review tracker {version}:")[0].split(", ") for version in (1, 2, 3, 4)]
    assert captions[0] == ["In progress", "Trace Imminent"]
    early, late = (int(numbers(text)[0]) for text in captions[1])
    assert 25 <= early <= 45 and 75 <= late <= 95
    for early, late in captions[2:]:
        assert 35 <= numbers(early)[0] <= 42 and 5 <= numbers(late)[0] <= 12


def test_found_place_stays_on_the_map(run):
    assert said(run("world"), "check review known") == ["no link before, link after"]


def test_job_gives_a_link_to_the_place(run):
    assert said(run("world"), "check review joblink") == ["picture 1, fetch 1, falsify 1"]


def test_tips_of_others_name_companies_only(run):
    """The rival and files speak of "their own servers".  The last entry of LANTERN only names places that are on the map."""
    assert said(run("world"), "check review hint") == ["others 0, known place 1, unknown place 0"]


def test_files_of_an_operator_are_renewed(run):
    """As in 1.3, and the command key is there again."""
    assert said(run("world"), "check review expire") == ["renewed, key there"]


def test_key_goes_back_to_the_internal_server(run):
    assert said(run("world"), "check review keyhome") == ["in the satellite, then at home"]


def test_compressed_false_file(run):
    assert said(run("world"), "check review packed") == ["Our file there is compressed, nobody can read it."]
