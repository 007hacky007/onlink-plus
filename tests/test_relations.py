"""Companies remember the player, and have partners and rivals."""

import re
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
    "found": f"{CHECK}trace\n",
    "trail": f"{CHECK}trail\n",
    "small": f"{CHECK}small\n{CHECK}lost\n",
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


def test_small_company_reads_no_logs(run):
    """Only computers that take legal action look for the visitor."""
    assert said(run("small"), "check relations small") == [opinions(0, 0, 0)]


def test_job_whose_computer_has_disappeared_is_nobodys_fault(run):
    assert said(run("small"), "check relations lost") == [f"1 jobs, {opinions(0, 0, 0)}"]


def test_trace_and_log_of_one_visit_count_once(run):
    assert said(run("found"), "check relations once") == [opinions(-25, -10, 5)]
    assert said(run("found"), "check relations again") == [opinions(-50, -20, 10)]


def trails(run, where):
    lines = said(run("trail"), f"check relations {where} version")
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


# Clients, targets and pay

CLIENT = "check world clients "
CLIENTS = {
    "draws": f"{CLIENT}neutral\n{CLIENT}circle:5\n{CLIENT}circle:2\n{CLIENT}targets\n{CLIENT}busy\n{CLIENT}disliked\n",
    "pay": "".join(f"{CLIENT}bonus:{n}\n" for n in (19, 20, 49, 50, -30)) + f"{CLIENT}read\n{CLIENT}learn\n",
    "page": (
        f"{CLIENT}list:60\npause 1000\nclick BBmessage 0\npause 3000\ntext bbs_details\npicture list\nclick bbs_accept\n"
        "pause 1000\nclick hud_todo\nclick todo_message 0\npause 1000\ntext mission_employer\n"
    ),
    "distrusts": (
        f"{CLIENT}chat:-30\npause 1000\nclick BBmessage 0\npause 3000\ntext bbs_details\nclick bbs_contact\npause 8000\n"
        "click contact_question 3 = I want more*\npause 3000\ncheck new route chat\nclick contact_question 4 = I want half*\npause 3000\n"
        f"check new route chat\n{CLIENT}state\n"
    ),
    "hostile": (
        f"{CLIENT}list:-60\npause 1000\nclick BBmessage 0\npause 3000\nclick bbs_accept\npause 5000\ntext bbs_details\n{CLIENT}state\n"
        f"click bbs_contact\npause 8000\ncheck new route chat\nbuttons\nclick contact_question 7 = OK, Fine*\npause 1000\n{CLIENT}state\n"
    ),
    "window": (
        "click hud_status\npause 1000\nclick status_relations\npause 500\ntext relations_nothing\nclick relations_title\n"
        f"{CLIENT}many:4\nclick hud_status\npause 1000\nclick status_relations\npause 500\ntext relations_row 0\ntext relations_row 1\n"
        "text relations_row 2\ntext relations_row 3\npicture relations\nclick relations_row 0\npause 8000\ntext msgbox_title\ntext msgbox_text\n"
        "picture neighbours\nclick msgbox_close\nclick relations_title\n"
        f"{CLIENT}many:60\nclick hud_status\npause 1000\nclick status_relations\npause 500\nbuttons\npicture many\nclick relations_title\n"
        f"{CLIENT}long\nclick hud_status\npause 1000\nclick status_relations\npause 500\nclick relations_row 0\npause 8000\ntext msgbox_title\n"
        f"picture long\nclick msgbox_close\nclick relations_title\n{CLIENT}page\npause 1500\n"
        "text companyscreen_partner 0\ntext companyscreen_partner 1\nbuttons\npicture company\n"
    ),
}


@pytest.fixture(scope="module")
def clients(tmp_path_factory):
    folder = tmp_path_factory.mktemp("clients")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in CLIENTS.items()}
    return lambda name, home=False: played[name].result()[home]


def shown(report, button):
    return said(report, f"text {button} =")


def test_neutral_player_gets_the_old_payment(clients):
    assert said(clients("draws"), "check clients neutral") == [
        "400 jobs, 0 with a bonus, 0 with a line, 0 with another payment"
    ]


def test_four_of_ten_jobs_come_from_the_circle(clients):
    five, two = (numbers(line)[1] for line in said(clients("draws"), "check clients circle"))
    assert 0.36 * 2000 <= five <= 0.48 * 2000  # 40%, and by chance some more
    assert two <= 0.05 * 2000


def test_half_of_the_targets_are_rivals(clients):
    both, one, none = (numbers(line)[0] for line in said(clients("draws"), "check clients targets"))
    assert 900 <= both <= 1120 and 900 <= one <= 1120 and none == 0


def test_target_fits_like_any_other(clients):
    assert [numbers(line)[2:] for line in said(clients("draws"), "check clients targets")] == [[0, 0, 0]] * 3
    assert said(clients("draws"), "check clients sizes") == ["0 wrong of 1000"]
    jobs, twice = numbers(said(clients("draws"), "check clients busy")[0])
    assert jobs >= 5 and twice == 0


@pytest.mark.parametrize(
    "opinion, percent, line",
    [
        (19, 0, "nothing"),
        (20, 5, "The client has worked with you before."),
        (49, 5, "The client has worked with you before."),
        (50, 10, "The client trusts you."),
        (-30, 0, "The client has heard bad things about you."),
    ],
)
def test_bonus(clients, opinion, percent, line):
    lines = said(clients("pay"), "check clients bonus")
    text = next(line for line in lines if line.startswith(f"{opinion}:")).partition(": ")[2]
    payment, most, paid, paidmost = numbers(text)
    assert paid == int(payment * (100 + percent) / 10000 + 0.5) * 100 if percent else paid == payment
    assert paidmost == int(most * (100 + percent) / 10000 + 0.5) * 100 if percent else paidmost == most
    assert text.endswith(f"page same, {line}")


def test_page_of_a_job_names_nobody(clients):
    client = said(clients("page"), "check clients client")[0]
    page = shown(clients("page"), "bbs_details")[0]
    assert page.endswith("The client trusts you.") and client not in page
    assert shown(clients("page"), "mission_employer") == [f"Employer : {client}"]


def test_distrusting_client_pays_nothing_in_advance(clients):
    report = clients("distrusts")
    assert shown(report, "bbs_details")[0].endswith("The client has heard bad things about you.")
    chat = " ".join(said(report, "check chat"))
    assert "After all we have heard about you? No." in chat and "Not a credit before." in chat
    assert said(report, "check clients state")[0].endswith("terms same 0")


def test_hostile_client_refuses_in_the_list_and_in_the_chat(clients):
    report = clients("hostile")
    refusal = "We remember what you did to us. Find another client."
    assert shown(report, "bbs_details") == [refusal]
    assert refusal in " ".join(said(report, "check chat"))
    assert not any("contact_question 6" in line for line in report)
    assert said(report, "check clients state") == ["1 in the list, 0 mine, terms same 0"] * 2


def test_list_stays_open_to_a_disliked_player(clients):
    assert numbers(said(clients("draws"), "check clients open")[0])[0] >= 700


def test_rivals_are_learned_from_accepted_jobs(clients, tmp_path):
    before, first, other, partner = numbers(said(clients("pay"), "check clients learn")[0])
    assert first == 1 and partner == 0 and before + other == 1  # one of them was in the file of the next test
    again = play_steps(tmp_path, f"{CLIENT}known\n", clients("pay", home=True), "clients-again")[0]
    assert said(again, "check clients known") == ["1"]


def test_file_names_a_rival(clients):
    """It has to be read, nothing is learned from an encrypted one."""
    assert said(clients("pay"), "check clients read") == ["0 1, names a rival yes"]


def test_relations_window(clients):
    report = clients("window")
    company, partner, rival, unknown = said(report, "check clients first")[0].split(";")
    assert shown(report, "relations_nothing")[0].startswith("No company thinks anything")
    rows = [shown(report, f"relations_row {i}")[0].split(" / ") for i in range(4)]
    assert rows[0] == [company, "Trusts you"]
    assert [word for _, word in rows] == ["Trusts you", "Friendly", "Distrusts you", "Hostile"]
    text = shown(report, "msgbox_text")[0]
    lines = [line.removesuffix("...") for line in text.split(" / ")]
    assert f"Partner: {partner}".startswith(lines[0]) and f"Rival: {rival}".startswith(lines[2])
    assert lines[3] == "Rival: not known to you" and unknown not in text
    assert re.fullmatch(r"W{15,40}\.\.\.", shown(report, "msgbox_title")[1])


def test_company_page_shows_partners_only(clients):
    report = clients("window")
    names = said(report, "check clients page")[0].split(";")
    assert shown(report, "companyscreen_partner 0") + shown(report, "companyscreen_partner 1") == names[:2]
    assert not any(name in line for line in report if "companyscreen" in line for name in names[2:])


# Striking back

STRIKE = "check world strikes "
STRIKES = {
    "letters": f"{STRIKE}letter\n",
    "distance": f"{STRIKE}beginner\n{STRIKE}distance\n",
    "lists": (
        f"{STRIKE}calm\n{STRIKE}list\nclick hud_status\npause 1000\nclick status_relations\npause 500\ntext relations_row 0\n"
        f"picture blacklist\nclick relations_title\n{STRIKE}delete\n{STRIKE}list\n{STRIKE}wait\n{STRIKE}list\n{STRIKE}gone\n"
    ),
    "saved": f"{STRIKE}plan\n",
}


@pytest.fixture(scope="module")
def strikes(tmp_path_factory):
    folder = tmp_path_factory.mktemp("strikes")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in STRIKES.items()}
    return lambda name, home=False: played[name].result()[home]


def test_hostile_company_writes_first(strikes):
    letters = [line.split(";") for line in said(strikes("letters"), "check strikes letter")]
    assert len(letters) == 3
    for (count, company, victim, sender, subject, body), reason in zip(
        letters, ["You were in our computers.", "we got nothing for it.", "the computers of our partner "], strict=True
    ):
        assert count == "1" and sender.startswith("internal@") and subject == "We know who you are"
        assert reason in body and body.count(company) == 1 and "Internal Services Machine" in body
        assert victim in body
    assert said(strikes("letters"), "check strikes list") == ["0 then 4, file yes"] * 3


def test_strikes_keep_their_distance(strikes):
    count, companies, days, own = numbers(said(strikes("distance"), "check strikes distance")[0])
    assert 7 <= count <= 9 and companies == 4 and days >= 7 and own >= 14


def test_beginner_is_spared(strikes):
    assert said(strikes("distance"), "check strikes beginner") == ["0 mails, 0 strikes"]


def test_who_makes_peace_in_time_is_spared(strikes):
    assert said(strikes("lists"), "check strikes calm") == ["0"]


def test_blacklist_closes_partners_and_theirs(strikes):
    """Who trusts the player is only friendly for a while, and the number that is saved stays."""
    assert said(strikes("lists"), "check strikes on")[0] == "4 names, 0 wrong, partner Friendly, saved 60, file yes"
    assert shown(strikes("lists"), "relations_row 0")[0].endswith(" / Friendly, you are on a blacklist")


def test_deleting_the_file_ends_it_at_once(strikes):
    assert said(strikes("lists"), "check strikes deleted") == ["0 refuse, partner Trusts you"]


def test_it_ends_after_ten_days_and_the_file_goes(strikes):
    assert said(strikes("lists"), "check strikes after") == ["9 days: 4 refuse, file yes", "11 days: 0 refuse, file no"]


def test_company_that_is_gone_takes_its_list_along(strikes):
    assert said(strikes("lists"), "check strikes gone") == ["0 refuse"]


def test_strike_survives_saving(strikes, tmp_path):
    assert said(strikes("saved"), "check strikes planned") == ["4 refuse"]
    steps = f"{STRIKE}show\n{STRIKE}day\n{STRIKE}show\n"
    again = play_steps(tmp_path, steps, strikes("saved", home=True), "strikes-again")[0]
    before, after = (numbers(line) for line in said(again, "check strikes show"))
    assert before == [4, 1] and after[0] > 4 and after[1] == 2
