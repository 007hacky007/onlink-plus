"""The Neuromancer rating counts: who hires the player, who pays more and who writes to them."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("reputation"),
]
CHECK = "check world reputation "
POINTS = (-513, -129, -128, -33, -32, 0, 63, 64, 255, 256, 1500)
GAMES = {
    "points": f"{CHECK}shares\n" + "".join(f"{CHECK}points:{n}\n" for n in POINTS) + f"{CHECK}together\n",
    "pages": "".join(
        f"{CHECK}page:{n}\npause 1500\ntext companyscreen_reputation\nbuttons\npicture page{n}\n" for n in (1, -1)
    ),
    "good": f"{CHECK}quiet:0\n{CHECK}quiet:50\n{CHECK}quiet:-20\n{CHECK}rhythm\n{CHECK}quarter\n{CHECK}offers:200\n",
    "bad": f"{CHECK}offers:-60\n",
    "answers": f"{CHECK}answers\n{CHECK}leave\n",
}
# Destroying, removing a computer, closing an account; framing, tracing, removing a person
KINDS = {1: {2, 8, 11}, -1: {5, 6, 10}}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("reputation")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def test_one_company_in_five_has_each_character(run):
    good, bad, count = numbers(said(run("points"), "check reputation shares")[0])
    assert count >= 100
    assert 0.10 <= good / count <= 0.32 and 0.10 <= bad / count <= 0.32


@pytest.mark.parametrize(
    "points, ruthless, others, honourable",
    [
        (-513, "10", "0", "no"),
        (-129, "10", "0", "no"),
        (-128, "10", "0", "0"),
        (-33, "10", "0", "0"),
        (-32, "0", "0", "0"),
        (0, "0", "0", "0"),
        (63, "0", "0", "0"),
        (64, "0", "0", "10"),
        (255, "0", "0", "10"),
        (256, "no", "0", "10"),
        (1500, "no", "0", "10"),
    ],
)
def test_points_decide(run, points, ruthless, others, honourable):
    line = next(line for line in said(run("points"), "check reputation points") if line.startswith(f"{points}:"))
    assert line.split(": ")[1].split(",")[0].split() == [ruthless, others, honourable]


def test_list_stays_open_at_both_ends(run):
    opened = [numbers(line)[-1] for line in said(run("points"), "check reputation points")]
    assert len(opened) == len(POINTS) and min(opened) >= 700


def test_opinion_and_reputation_together_are_15_percent(run):
    assert said(run("points"), "check reputation together") == ["15"]


def test_company_page_shows_its_character(run):
    assert said(run("pages"), "text companyscreen_reputation =") == ["Honourable", "Ruthless"]


@pytest.mark.parametrize("name, side", [("good", 1), ("bad", -1)])
def test_offer_suits_the_reputation(run, name, side):
    jobs = [line.split(";") for line in said(run(name), "check offers job")]
    assert len(jobs) == 30
    kinds = {numbers(numbered)[0] for numbered, *_ in jobs}
    assert kinds == KINDS[side]
    for numbered, paid, listed, race, subject in jobs:
        wanted, got, character = numbers(numbered)
        assert (got, character) == (wanted, side)
        assert (paid, listed, race, subject) == ("paid", "same", "never", "We have an agreement")


def test_private_client_pays_a_quarter_more(run):
    assert said(run("good"), "check offers quarter") == ["5000 5500"]


def test_no_offer_in_the_middle_or_for_beginners(run):
    assert said(run("good"), "check offers quiet") == ["0", "0", "0"]


def test_about_one_offer_in_ten_days(run):
    assert 7 <= numbers(said(run("good"), "check offers rhythm")[0])[0] <= 12


def test_offer_is_accepted_once(run):
    assert said(run("answers"), "check offers answer") == [
        "first: 1 jobs, We have an agreement",
        "second: 0 jobs, Too late",
        "late: 0 jobs, Too late",
    ]


def test_offer_survives_saving(run, tmp_path):
    again = play_steps(tmp_path, f"{CHECK}take\n", run("answers", home=True), "reputation-again")[0]
    assert said(again, "check offers taken") == ["1 jobs, We have an agreement"]
