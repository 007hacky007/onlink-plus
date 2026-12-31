"""Whoever acts against the player leaves a way to their own computer, and the proof of who paid lies there."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("trail")]
CHECK = "check target trail "
GAMES = {
    "ways": f"{CHECK}ally\n{CHECK}ways\n",
    "proof": "".join(f"{CHECK}{step}\n" for step in ("read", "answer-publish", "answer-sell", "answer-peace", "unclear", "old", "home", "cold", "gone")),
    "saved": f"{CHECK}prepare\n{CHECK}show\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("trail")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def test_trail_leads_to_the_agent(run):
    """100 of them. Only ordinary companies and banks are on the way, and the proof lies at the end."""
    assert said(run("ways"), "check trail ways") == ["0 wrong, 2 to 4 servers, 0 without a proof, 0 other first"]


def test_at_most_one_log_is_deleted_and_can_be_restored(run):
    most, trails = numbers(said(run("ways"), "check trail covered")[0])[:2]
    assert most == 1 and 30 <= trails <= 70


@pytest.mark.parametrize("rating, encryption", [(6, 5), (7, 5), (9, 7), (12, 7)])
def test_proof_names_the_company_when_decrypted(run, rating, encryption):
    line = next(line for line in said(run("proof"), "check trail read") if line.startswith(f"{rating};"))
    _, level, locked, opened, _ = line.split(";", 4)
    assert (int(level), locked, opened) == (encryption, "not named", "names both")


@pytest.mark.parametrize(
    "answer, news, paid, own, rivals, days",
    [("publish", 1, 0, -80, 0, 120), ("sell", 0, 150, -80, 10, 0), ("peace", 0, 0, -10, 0, 60)],
)
def test_what_the_player_does_with_it(run, answer, news, paid, own, rivals, days):
    """News and 120 quiet days, or one and a half jobs and a friend, or peace for 60 days."""
    line = said(run("proof"), f"check trail answer-{answer}")[0].split(";")
    assert line[0] == "1 mail, three answers" and numbers(line[1]) == [news]
    assert paid - 1 <= numbers(line[2])[0] <= paid and numbers(line[3]) == [own, rivals]
    assert abs(numbers(line[4])[0] - days) <= 2 if days else numbers(line[4]) == [0]  # the calendar counts long times by months
    assert line[5] == ("others changed" if answer == "sell" else "others same")


@pytest.mark.parametrize("answer", ["publish", "sell", "peace"])
def test_proof_counts_once(run, answer):
    """Neither the same answer nor another one changes anything again."""
    first, second, other = (line.split(";") for line in said(run("proof"), f"check trail answer-{answer}"))
    assert first[1:6] == second[1:6] == other[1:6] and second[6] == other[6] == "Re" != first[6]


def test_answer_that_is_not_clear_costs_nothing(run):
    assert said(run("proof"), "check trail unclear") == ["Re, then 1 news"]


def test_old_proof_is_worthless(run):
    assert said(run("proof"), "check trail old") == ["Too late for that, 0 news", "Re, 0 news"]


def test_trail_is_cold_after_12_days(run):
    assert said(run("proof"), "check trail cold") == ["open, then closed, file gone, copy stays"]


def test_agent_or_company_is_gone(run):
    assert said(run("proof"), "check trail gone") == [
        "closed, file gone, 0 mails",
        "closed, file gone, 0 mails",
        "closed, file gone, 1 mails",
    ]


def test_whoever_finds_the_computer_learns_whose_it_is(run):
    """The computer asks for a voice, so the telephone has to be known."""
    assert said(run("proof"), "check trail home") == ["1 mail, name and telephone, link"]


def test_ally_never_does_it(run):
    assert said(run("ways"), "check trail ally") == ["0 as an ally, some as an enemy, 0 the player, 0 of a story"]


def test_trail_survives_saving(run, tmp_path):
    before = said(run("saved"), "check trail show")
    again = play_steps(tmp_path, f"{CHECK}show\n", run("saved", home=True), "trail-again")[0]
    fields = dict(part.split(";", 1) for part in before[0].split("|") if ";" in part)
    assert all(fields[name] for name in ("place", "first", "home", "agent", "company", "title", "until"))
    assert before[0].count("proof;") == 2 and not before[0].startswith("no file")
    assert said(again, "check trail show") == before
