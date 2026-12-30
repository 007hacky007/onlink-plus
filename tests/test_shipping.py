"""Token locks, the Token Cloner, the freight database and the jobs with consignments.

Checks that do not disturb each other share a game, and the games run side by side.
"""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, old_save, play_steps, said  # noqa: F401

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("shipping")]


def clone(version):
    """Aim the tool at the lock of a computer and wait until it opens."""
    return f"""
check new token lock
check run Token_Cloner {version}
pause 500
click tokenscreen_code
wait tokencloner_progress * = Finished*
check new token state
click tokencloner_close *
"""


FREIGHT = "199.173.225.31"
SEARCH = """
click menuscreentext 0 *
wait name 0 0
click name 0 0
type fc-000007
key return
wait freight_number = FC-000007
pause 500
"""
BACK = "click freight_close\nwait name 0 0\nclick Cancel *\nwait menuscreentext 0 *\npause 500\n"
CONSIGNMENT = f"""
check new freight state
check new freight known
connect {FREIGHT}
wait messagescreen_click *
click messagescreen_click *
wait menuscreentext 1 *
pause 500
{SEARCH}text freight_receiver
picture public
buttons
{BACK}click menuscreentext 1 *
wait highsecurity_systemtitle 0
click highsecurity_systemtitle 0
wait useridscreen_code
click useridscreen_code 0
pause 800
click useridscreen_proceed
wait highsecurity_systemtitle 1
check run Token_Cloner 3
pause 500
click highsecurity_systemtitle 1
click tokenscreen_code
wait highsecurity_proceed
pause 500
click highsecurity_proceed
wait menuscreentext 2 *
pause 500
{SEARCH}click freight_receiver
type Trinity
pause 300
picture edit
click freight_commit
wait msgbox_text = Denied*
click msgbox_close
gone msgbox_text
check new freight open
click freight_commit
wait msgbox_text = Consignment changed*
click msgbox_close
gone msgbox_text
check new freight tell
check new freight depart
click freight_receiver
type Neo
pause 300
click freight_commit
wait msgbox_text = Consignment has*
click msgbox_close
gone msgbox_text
check new freight tell
click freight_close
"""

# A beginner without a Monitor Bypass comes twice, and the trace runs each time
CLEAR = "key backspace\n" * 17  # Ready for loading
LOCKS = """
wait messagescreen_click *
click messagescreen_click *
wait menuscreentext 1 *
pause 300
click menuscreentext 1 *
wait highsecurity_systemtitle 0
click highsecurity_systemtitle 0
"""
CLONER = "click highsecurity_systemtitle 1\ncheck run Token_Cloner 1\npause 300\nclick tokenscreen_code\n"
HOLD = f"""
check new agent 3
check new ship hold
check new ship known
check new ship route
{LOCKS}check run Password_Breaker 1
pause 300
click useridscreen_code
wait useridscreen_code = rosebud
pause 200
click useridscreen_proceed
wait highsecurity_systemtitle 1
{CLONER}pause 16000
check trace
check new token leave
pause 1000
check new ship report
check new ship route
{LOCKS}wait useridscreen_code 0
click useridscreen_code 0
pause 800
click useridscreen_proceed
wait highsecurity_systemtitle 1
{CLONER}wait highsecurity_proceed
check run Proxy_Disable 1
click securitydisable_title *
click highsecurity_proceed
wait menuscreentext 2 *
pause 300
{SEARCH}click freight_status
{CLEAR}type Customs inspection
pause 300
picture hold
wait securitydisable_progress * = Success*
click freight_commit
wait msgbox_text = Consignment changed*
click msgbox_close
check trace
check new token leave
check new ship report
"""

GAMES = {
    "hold": HOLD,
    "many": "check new agent 5\ncheck new ship many\ncheck new ship tiers\ncheck new ship news\n",
    "jobs": "check new agent 3\ncheck new ship redirect\ncheck new ship half\ncheck new ship report\ncheck new ship change\n"
            "check new ship report\ncheck new ship papers\ncheck new ship change\ncheck new ship report\n"
            "check new ship papers\ndate 8\npause 500\ncheck new ship late\n",
    "full": "check new agent 3\ncheck new ship box\ncheck new ship change\ncheck new ship take\ncheck new ship full\n"
            "check new ship report\ndate 2\npause 1000\ncheck new ship mails\n",
    "box": "check new agent 3\ncheck new ship box\ncheck new ship change\ncheck new ship report\n"
           "check new ship box\ncheck new ship change\ncheck new ship take\ncheck new ship report\n"
           "check new ship early\ndate 2\npause 1000\ncheck new ship mails\ncheck new ship offered\n"
           "date 1\npause 500\ndate 1\npause 500\ndate 1\npause 500\ncheck new ship waits\n",
    "clone": "check give Token_Cloner 1\ncheck new token codes\n" + clone(1) + clone(2) + clone(3) + "check shop\n",
    "early": "check new token early\ncheck new token traced\ncheck run Token_Cloner 1\npause 500\ncheck trace\n"
             "click tokenscreen_code\npause 1500\ncheck trace\ncheck new token leave\n",
    "keep": "check new token lock\ncheck run Token_Cloner 1\npause 500\nclick tokenscreen_code\npause 12000\n"
            "check new token leave\npause 500\ncheck new token state\n",
    "freight": CONSIGNMENT,
    "days": "date 3\npause 500\ncheck new freight state\ndate 30\npause 500\ncheck new freight state\n",
}


@pytest.fixture(scope="module")
def games(tmp_path_factory):
    folder = tmp_path_factory.mktemp("shipping")
    with ThreadPoolExecutor(6) as pool:
        yield {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}


def test_code_is_the_same_for_five_seconds_and_then_another(games):
    same, changed, tried, digits, other = numbers(said(games["clone"].result()[0], "check codes")[0])
    assert (same, changed, tried, digits, other) == (5, 2000, 2000, 6, 1)


def test_cloner_opens_the_lock_after_enough_codes(games):
    states = [numbers(line) for line in said(games["clone"].result()[0], "check token")]
    assert [heard for heard, _, _ in states] == [5, 4, 3]
    for heard, is_open, seconds in states:
        assert is_open == 1 and 5 * (heard - 1) <= seconds <= 5 * heard + 3


def test_one_code_less_is_a_gamble(games):
    opened, tried, kept = numbers(said(games["early"].result()[0], "check early")[0])
    assert tried == 400 and 160 <= opened <= 240
    assert kept == 0  # the codes are lost when it goes wrong


def test_monitor_notices_the_cloner(games):
    before, after = said(games["early"].result()[0], "check trace")
    assert before.startswith("sleeps") and after.startswith("runs")


def test_codes_last_over_a_saved_game_but_not_two_days(games, tmp_path):
    report, home = games["keep"].result()
    heard = numbers(said(report, "check token")[0])[0]
    assert heard in (2, 3)
    report, _ = play_steps(tmp_path, "check new token state\ndate 2\npause 500\ncheck new token state\n", home)
    assert [numbers(line)[0] for line in said(report, "check token")] == [heard, 0]


def database(line):
    keys = ("computers", "proxy", "monitor", "speed", "waiting", "departed", "listed", "wrong")
    return dict(zip(keys, numbers(line), strict=True))


@pytest.fixture(scope="module")
def loaded(old_save, tmp_path_factory):  # noqa: F811
    folder = tmp_path_factory.mktemp("old")
    first, home = play_steps(folder, "check new freight state\n", old_save, "first")
    again, _ = play_steps(folder, "check new freight state\n", home, "again")
    return first, again


def test_freight_database_is_in_new_worlds(games):
    found = database(said(games["freight"].result()[0], "check freight")[0])
    assert found["computers"] == found["proxy"] == found["monitor"] == found["listed"] == 1
    assert 13 <= found["speed"] <= 17 and found["waiting"] == 40 and found["wrong"] == 0


def test_older_saved_game_gets_it_once(loaded):
    for report in loaded:
        found = database(said(report, "check freight")[0])
        assert found["computers"] == 1 and found["waiting"] == 40 and found["wrong"] == 0


def test_departed_consignments_make_room_for_new_ones(games):
    for line in said(games["days"].result()[0], "check freight"):
        found = database(line)
        assert found["waiting"] == 40 and found["departed"] < 60 and found["wrong"] == 0


def test_everybody_can_search_but_not_change(games):
    report = games["freight"].result()[0]
    shown = next(line for line in report if line.startswith("text freight_receiver"))
    assert len(shown.split(" = ")[1]) > 2
    buttons = next(line for line in report if line.startswith("buttons"))
    assert "freight_close" in buttons and "freight_commit" not in buttons


def test_consignment_can_be_changed_until_it_departs(games):
    before, after = said(games["freight"].result()[0], "check receiver")
    assert before.endswith("Trinity") and after == before


def test_thousand_shipping_jobs_can_be_done(games):
    line = said(games["many"].result()[0], "check shipping")[0]
    made, impossible, twice, soonest, latest, average, offers = numbers(line)
    assert (made, impossible, twice) == (1000, 0, 0)
    assert 72 <= soonest and latest <= 144  # hours until the departure
    assert 4300 < average < 6000 and 90 < offers < 160


def test_beginner_holds_a_consignment_in_two_visits(games):
    report = games["hold"].result()[0]
    early, done = said(report, "check report")
    assert early.startswith("no") and done.startswith("yes")
    job = numbers(said(report, "check agreed")[0])
    assert numbers(done)[0] == job[0] > 0  # the payment
    assert all(line.startswith("runs") for line in said(report, "check trace"))


def test_consignments_are_redirected_and_get_other_papers(games):
    reports = said(games["jobs"].result()[0], "check report")
    assert [line.split(",")[0] for line in reports] == ["no", "yes", "yes"]  # first without the new city


def test_after_the_departure_the_job_has_failed(games):
    assert said(games["jobs"].result()[0], "check late") == ["missions 0, mails 1, change refused"]


def test_hardware_comes_instead_of_the_credits(games):
    report = games["box"].result()[0]
    left, taken = said(report, "check report")
    paid, _ = numbers(left)
    assert left.startswith("yes") and paid > 0
    assert taken.startswith("yes") and numbers(taken) == [0, 1]  # no credits, and a mail about the box
    for line in said(report, "check offer"):
        payment, cost = numbers(line)
        assert payment <= cost <= 1.5 * payment
    assert said(report, "check mails") == ["upgrade complete 1"]


def test_box_that_does_not_fit_any_more_is_paid_as_agreed(games):
    report = games["full"].result()[0]
    paid, boxes = numbers(said(report, "check report")[0])
    assert paid == numbers(said(report, "check agreed")[0])[0] and boxes == 0
    assert said(report, "check mails") == ["upgrade complete 0"]


def test_no_box_when_the_client_has_paid_before(games):
    assert said(games["box"].result()[0], "check early") == ["no box, departure is the due date"]


def test_consignment_waits_until_somebody_accepts_the_job(games):
    assert said(games["box"].result()[0], "check waits") == ["offered, there, not departed"]


def test_job_is_offered_now_and_then(games):
    # The game only leans towards the shares in GenerateTier3Mission and GenerateTier5Mission
    for line in said(games["many"].result()[0], "check tier"):
        _, found, made = numbers(line)
        assert made > 300 and 0.05 < found / made < 0.30


def test_one_job_in_three_is_in_the_news_the_day_after(games, tmp_path):
    report, home = games["many"].result()
    stories, _ = numbers(said(report, "check stories")[0])
    assert 17 <= stories <= 43
    report, _ = play_steps(tmp_path, "date 2\npause 500\ncheck new ship printed\n", home)  # it was saved
    assert numbers(said(report, "check printed")[0]) == [stories, 0]
