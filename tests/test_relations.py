"""Companies remember the player, and have partners and rivals."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("relations"),
]
CHECK = "check world relations "
GAMES = {
    "rings": f"{CHECK}rings\n{CHECK}events\n{CHECK}fade\n{CHECK}gone\n",
    "found": f"{CHECK}trace\n{CHECK}trail\n",
    "giving-up": (
        f"{CHECK}job\npause 1000\nclick hud_todo\nclick todo_message 0\nclick mission_abandon\n"
        f"click mission_abandon\npause 500\n{CHECK}show\n{CHECK}digest\n"
    ),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("relations")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def opinions(own, partner, rival):
    """The company, its two partners and its two rivals."""
    return " ".join(map(str, [own, partner, partner, rival, rival]))


def test_everybody_has_two_partners_and_two_rivals(run):
    ordinary, _, wrong, others, special = numbers(said(run("rings"), "check relations rings")[0])
    assert ordinary >= 100 and wrong == others == special == 0


def test_they_are_the_same_after_loading(run, tmp_path):
    before = said(run("giving-up"), "check relations digest")
    again = play_steps(tmp_path, f"{CHECK}digest\n", run("giving-up", home=True), "relations-again")[0]
    assert before and said(again, "check relations digest") == before


@pytest.mark.parametrize(
    "event, own, partner, rival",
    [
        ("done", 10, 3, 0),
        ("part", 5, 0, 0),
        ("contract", 5 + 10, 5, 0),  # its last part, and the whole on top
        ("failed", -15, 0, 0),
        ("caught", -25, -10, 5),
    ],
)
def test_events_change_opinions(run, event, own, partner, rival):
    assert said(run("rings"), f"check relations {event}") == [opinions(own, partner, rival)]


def test_opinion_has_limits(run):
    assert said(run("rings"), "check relations limits") == ["100 -100"]


def test_giving_up_counts_as_failed(run):
    assert said(run("giving-up"), "check relations show") == [opinions(-15, 0, 0)]


def test_story_and_fines_change_nothing(run):
    assert said(run("rings"), "check relations nothing") == [opinions(0, 0, 0) + ", 0 0"]


def test_finished_trace_is_known(run):
    assert said(run("found"), "check relations trace") == [opinions(-25, -10, 5)]


def test_trace_and_log_of_one_visit_count_once(run):
    assert said(run("found"), "check relations once") == [opinions(-25, -10, 5)]
    assert said(run("found"), "check relations again") == [opinions(-50, -20, 10)]


def trails(run, where):
    lines = said(run("found"), f"check relations {where} version")
    return {line[0]: line[3:] for line in lines}


def test_log_that_leads_home_is_known(run):
    assert trails(run, "trail")["0"].startswith(opinions(-25, -10, 5))


@pytest.mark.parametrize("version", "1234")
def test_deleted_log_breaks_the_trail(run, version):
    assert trails(run, "trail")[version].startswith(opinions(0, 0, 0))


@pytest.mark.parametrize("version", "1234")
def test_deleted_log_on_the_target_breaks_it(run, version):
    assert trails(run, "target")[version] == opinions(0, 0, 0)


def test_looking_changes_no_log(run):
    assert [line.endswith("logs same") for line in trails(run, "trail").values()] == [True] * 5


def test_opinion_fades(run):
    assert said(run("rings"), "check relations fade") == ["5 -5", "0 0"]


def test_partner_that_is_gone_is_left_out(run):
    assert said(run("rings"), "check relations gone") == ["1 partners, 1 rivals, -15 -7 5"]
