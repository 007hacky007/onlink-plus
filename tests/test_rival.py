"""One agent of the world knows the player: they take jobs, leave notes, and are an enemy or an ally."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("rival"),
]
CHECK = "check world rival "
RACE = "check world race "
GAMES = {
    "appear": f"{CHECK}appear\n{CHECK}ranking\n{CHECK}rating\n{CHECK}write\n{CHECK}notes\n{CHECK}chance\n",
    "with": f"{CHECK}sixty:1\n",
    "without": f"{CHECK}sixty:0\n",
    "safe": f"{CHECK}safe\n{CHECK}accounts\n{CHECK}arrest\n",
    "asks": f"{CHECK}jail\n" + "".join(f"{CHECK}log:{n}\n" for n in range(5)) + f"{CHECK}never\n",
    "list": (
        f"{CHECK}take\npause 1000\nclick BBmessage 0\npause 3000\nclick bbs_contact\npause 8000\n{CHECK}taken\n"
        "click contact_question 6 = OK, agreed*\npause 3000\ncheck new route chat\nclick contact_question 7 = No thanks*\npause 1500\n"
        "click BBmessage 0\npause 3000\ntext bbs_details\npicture taken\nclick bbs_accept\npause 4000\ntext bbs_details\n"
        f"click bbs_contact\npause 4000\ntext bbs_details\n{CHECK}later\n"
    ),
    "races": "".join(f"{RACE}{step}\n" for step in ("chance", "kinds", "ignore", "win:0", "win:15", "haggle", "lose", "late", "visited", "jail")),
    "bounties": f"{RACE}bounty\n{RACE}letters\n{RACE}enemy\n",
    "ally": f"{RACE}ally\n",
    "orphan": f"{RACE}orphan\n",
    "racing": f"{RACE}running\npause 1000\nclick hud_todo\nclick todo_message 0\npause 1500\ntext mission_description\n{RACE}show\n",
    "saved": f"{CHECK}prepare\n{CHECK}show\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("rival")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def test_appears_at_confident_with_a_mail(run):
    count, handle, rating, target, photo, sender, subject = said(run("appear"), "check rival appear")[0].split(";")
    assert count == "0 mails, then 1" and handle and rating in ("4", "5") and target == "none" and int(photo) > 0
    assert sender.endswith("@agents.uplinkcorp.net") and subject == "Your name comes up a lot"


def test_is_in_the_ranking(run):
    assert said(run("appear"), "check rival ranking") == ["yes"]


def test_rating_stays_within_one_step(run):
    before, soon, later, last = numbers(said(run("appear"), "check rival rating")[0])
    assert before <= 5 and soon - before <= 2
    assert 7 <= later <= 9 and 7 <= last <= 9


def test_has_three_answers(run):
    answers = said(run("appear"), "check rival answers")
    assert len(answers) == 4 and len(set(answers)) == 3 and answers[3] == answers[0]


def test_note_can_be_read(run):
    """It names them, and never who is a client. Some have a login in them, or say where a prototype is."""
    notes = [line.split(";") for line in said(run("appear"), "check rival note")]
    assert len(notes) == 20
    for handle, text, clients, hint in notes:
        assert text.rstrip("|").endswith(f"- {handle}") and "{" not in text and clients == "0"
        assert not hint or re.search(r"Name: .+\|Code: .+", hint) or hint.startswith("Prototype|")
    assert 1 <= sum(bool(hint) for *_, hint in notes) <= 14
    assert len({text for _, text, *_ in notes}) >= 8


def test_only_five_notes_lie_around(run):
    assert said(run("appear"), "check rival lying") == ["5"]


def test_one_server_in_ten_has_a_note(run):
    assert 60 <= numbers(said(run("appear"), "check rival chance")[0])[0] <= 140


def test_takes_only_jobs_of_a_week(run):
    _, taken, young, together, _ = numbers(said(run("with"), "check rival sixty")[0])
    assert 9 <= taken <= 15 and young == together == 0


def test_list_is_as_long_as_without_them(run):
    longs = [numbers(said(run(name), "check rival sixty")[0])[-1] for name in ("with", "without")]
    assert abs(longs[0] - longs[1]) <= 0.15 * longs[1], longs


def test_taken_job_shows_who_for_a_day(run):
    report = run("list")
    taken, handle = said(report, "check rival took")[0].split(";")
    assert taken == "yes" and "The mission is not available anymore." in " ".join(said(report, "check chat"))
    page, accept, contact = said(report, "text bbs_details =")
    assert page.endswith(f"Taken by Agent {handle}")
    assert accept == contact == f"You are too late. Taken by Agent {handle}."
    assert said(report, "check rival later") == ["1 then 0, 0 mine"]


def test_nobody_else_harms_them(run):
    assert said(run("safe"), "check rival has") == []
    assert said(run("safe"), "check rival safe") == ["0 0 0 0, alive"]


def test_no_job_picks_their_bank_account(run):
    """Neither to look at the balance nor to send money away."""
    assert said(run("safe"), "check rival accounts") == ["some, drawn 0"]


def test_player_can_have_them_arrested(run):
    report = run("safe")
    assert said(report, "check rival arrested") == ["injail enemy -60, behind bars"]
    assert said(report, "check rival after 29 days") == ["injail enemy -60"]
    assert said(report, "check rival after 31 days") == ["active enemy -60, free, I am back"]


def test_second_time_they_are_gone_and_somebody_new_comes(run):
    assert said(run("safe"), "check rival second time") == ["gone enemy -100, 1 mails"]  # from Uplink
    assert said(run("safe"), "check rival somebody new") == ["active competitor 0, another name"]


def test_they_ask_for_help_and_become_an_ally(run):
    state, mail = said(run("asks"), "check rival asks")[0].split(";", 1)
    assert state == "active before, injail competitor 0, a job"
    assert "criminal database" in mail
    assert said(run("asks"), "check rival freed") == ["active ally 40, job done"]


@pytest.mark.parametrize("version", "1234")
def test_log_request(run, version):
    line = next(line for line in said(run("asks"), "check rival log") if line.startswith(version))
    # At 100 there is nothing to win any more
    assert re.fullmatch(rf"{version}: 1 logs, (40|20|0) more, Clean", line)


def test_log_that_stays_costs_nothing(run):
    assert said(run("asks"), "check rival log")[0] == "0: 1 logs, 0 more, Never mind"


def test_enemy_asks_for_nothing(run):
    assert said(run("asks"), "check rival never")[0].startswith("active enemy")


def test_job_to_free_them_ends_with_their_time(run):
    """After 30 days nobody can do it any more. That is no failure."""
    assert said(run("safe"), "check rival job to free them") == ["0 left, 0 failed, 0 points"]


def test_state_survives_saving(run, tmp_path):
    before = said(run("saved"), "check rival show")
    again = play_steps(tmp_path, f"{CHECK}show\n", run("saved", home=True), "rival-again")[0]
    assert before and "logip" in before[0] and "note" in before[0]
    assert said(again, "check rival show") == before


def test_one_job_in_ten_brings_a_bet(run):
    assert 140 <= numbers(said(run("races"), "check race chance")[0])[0] <= 260


def test_which_jobs_can_be_a_race(run):
    """Copy, destroy. Not: other kinds, half or all in advance, contracts, private offers, 71 hours, stories, 25% already."""
    assert said(run("races"), "check race kinds") == ["yes yes no no no no no no no no"]


def test_ignoring_changes_nothing(run):
    subject, text = said(run("races"), "check race offer")[0].split(";", 1)
    assert subject == "I bet I am faster" and "800 credits" in text
    assert said(run("races"), "check race ignored") == ["0 hours less, 4000 credits, 0 points"]


@pytest.mark.parametrize("before, paid", [(0, 4800), (15, 5000)])
def test_winning(run, before, paid):
    line = next(line for line in said(run("races"), "check race win") if line.startswith(f"{before};"))
    _, hours, start, second, credits, points, end, after = line.split(";")
    assert 48 <= numbers(hours)[0] <= 73 and start == "The clock is running" and second == "same"
    assert (credits, points, end) == (f"{paid} credits", "5 points", "You were faster")
    assert after == "Too late, 0 more"


def test_negotiating_does_not_raise_the_bet(run):
    assert said(run("races"), "check race haggle") == ["800 800"]


def test_losing_costs_no_rating(run):
    assert said(run("races"), "check race lose") == [
        "1 then 0 missions, 0 credits, 0 0 rating, 30 opinion, 0 points, I was faster"
    ]


def test_late_answer_does_nothing(run):
    assert said(run("races"), "check race late") == ["never, 0 hours less, Too late"]


def test_no_bet_after_the_work(run):
    """Nobody bets with somebody who was there already."""
    assert said(run("races"), "check race visited") == [
        "The clock is running;running;0 hours less",
        "Too late;never;0 hours less",
    ]


def test_nobody_races_from_a_cell(run):
    assert said(run("races"), "check race jail") == ["shorter, never, 0 hours less"]


def test_bounty_forces_one_race(run):
    counts, company, mail = said(run("bounties"), "check race bounty")[0].split(";", 2)
    assert counts == "0 lists, none, then running, shorter" and mail.startswith(f"{company} pays me")
    assert said(run("bounties"), "check race again") == ["0 then running"]


def test_friend_takes_no_bounty(run):
    assert said(run("bounties"), "check race friend") == ["1 lists, A change of plan"]


def test_company_announces_the_bounty(run):
    counts, text = said(run("bounties"), "check race letters")[0].split(";", 1)
    bounties, lists = numbers(counts)
    assert bounties >= 5 and lists >= 5 and bounties + lists == 40
    assert "list" not in text and "10 days" not in text and "to be faster than you" in text


def test_enemy_forces_or_talks(run):
    counts, company, text = said(run("bounties"), "check race enemy")[0].split(";", 2)
    races, talks, days = numbers(counts)
    # Ten times 20 days, and perhaps a bounty that was still open
    assert 9 <= races + talks <= 11 and races and talks and days >= 14 and company in text


def test_ally_never_races_and_gives_tips(run):
    races, company, percent = said(run("ally"), "check race ally")[0].split(";")
    tips = [line.split(";", 2) for line in said(run("ally"), "check race tip")]
    assert races == "0 races" and percent == "15 percent"
    assert [subject for _, subject, _ in tips] == ["Be careful", "Something for you", "Be careful"]
    assert tips[0][2].startswith(company) and re.search(r"They pay\|? ?\d+ credits now", tips[1][2])


def test_panel_shows_the_time(run):
    assert said(run("racing"), "text mission_description =")[0].startswith("Test / RACE UNTIL: ")


def test_running_race_survives_saving(run, tmp_path):
    before = said(run("racing"), "check race show")
    again = play_steps(tmp_path, f"{RACE}show\n", run("racing", home=True), "racing-again")[0]
    assert before and before[0].startswith("running;") and "forcedby" in before[0]
    assert said(again, "check race show") == before


def test_job_whose_computer_is_gone_does_not_end_the_game(run):
    assert said(run("orphan"), "check race orphan") == ["as before"]
