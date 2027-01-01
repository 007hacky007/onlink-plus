"""Retina Scanner and Printer, the International News Database and the jobs with its stories.

Checks that do not disturb each other share a game, and the games run side by side.
"""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, old_save, play_steps, said  # noqa: F401

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("news")]

MEDICAL = "check new retina medical\npause 1500\ncheck new retina shown\n"
SOCIAL = "check new retina social\npause 1500\ncheck new retina shown\n"

SAMPLE = f"""
check new agent 5
{MEDICAL}picture record
check new retina full
click retina_download
wait msgbox_text = Not enough*
click msgbox_close
gone msgbox_text
check new retina files
check new retina room
click retina_download
wait msgbox_text = Copied*
click msgbox_close
gone msgbox_text
check new retina files
{SOCIAL}"""

# The sample in the memory first, then the scanner
PRINT = """
check new retina {who}
check new retina lock
check run Retina_Printer {version}
pause 300
check new retina choose
pause 500
click {by}
wait retinaprinter_progress * = Printing*
pause 1500
picture {who}
wait retinaprinter_progress * = {end}*
pause 500
check new retina state
check trace
"""

NEWS = "199.173.225.44"
MENU = f"""
connect {NEWS}
wait messagescreen_click *
click messagescreen_click *
wait menuscreentext 1 *
pause 1300
"""
EDIT = """
click newsedit_story {story}
pause 2300
"""
CLEAR = "key backspace\n" * 12
# Three stories: 0 files stolen from a company, 1 an arrest, 2 one of a plot
PRESS = f"""
check new agent 5
check new press stories
check new retina right
{MENU}click menuscreentext 2 *
pause 1000
picture menu
click menuscreentext 1 *
wait highsecurity_systemtitle 0
click highsecurity_systemtitle 0
wait useridscreen_code
click useridscreen_code 0
pause 800
click useridscreen_proceed
wait highsecurity_systemtitle 1
click highsecurity_systemtitle 1
wait retinascreen_strip
check run Retina_Printer 3
pause 300
check new retina choose
pause 300
click retinaprinter_print *
wait highsecurity_proceed
click retinaprinter_close *
click highsecurity_proceed
wait menuscreentext 2 *
pause 1300
click menuscreentext 2 *
wait newsedit_close
{EDIT.format(story=1)}click newsedit_withdraw
wait msgbox_text = Denied*
click msgbox_close
gone msgbox_text
check new press open
{EDIT.format(story=2)}click newsedit_withdraw
wait msgbox_text = Only the publisher*
click msgbox_close
gone msgbox_text
{EDIT.format(story=1)}click newsedit_newname
type Nobody Atall
click newsedit_change
wait msgbox_text = Nobody*
click msgbox_close
gone msgbox_text
click newsedit_newname
{CLEAR}type Clair Patterson
pause 300
picture edit
click newsedit_change
wait msgbox_text = The story*
click msgbox_close
gone msgbox_text
check new press tell
{EDIT.format(story=0)}click newsedit_withdraw
wait msgbox_text = The story*
click msgbox_close
gone msgbox_text
check new press tell
check new press file
click newsedit_submit 0
wait msgbox_text = The story*
click msgbox_close
gone msgbox_text
check new press tell
click newsedit_submit 0
wait msgbox_text = This story*
click msgbox_close
gone msgbox_text
click newsedit_story 1
pause 300
check new press expire
click newsedit_withdraw
wait msgbox_text = This story*
click msgbox_close
gone msgbox_text
click newsedit_close
wait menuscreentext 0 *
pause 1300
click menuscreentext 0 *
wait news_exit
click news_story 0
pause 2300
text news_details box
picture read
click news_exit
wait menuscreentext 0 *
check new press shares
check new press logs
check new press leave
"""

# A whole job as an agent of tier 5 does it, with bought tools only: the eye first, then the news
BYPASS = "".join(f"""check run {tool} 3
pause 300
click analyser_system {place}
pause 1300
""" for tool, place in (("Monitor_Bypass", 2), ("Proxy_Bypass", 0), ("Firewall_Bypass", 1)))
JOB = f"""
check new agent 5
check new news {{kind}}
{MEDICAL}click retina_download
wait msgbox_text = Copied*
click msgbox_close
gone msgbox_text
check new news route
wait messagescreen_click *
click hud_analyser
wait analyser_system 2
pause 1500
{BYPASS}check trace
click hud_analyser
click messagescreen_click *
wait menuscreentext 1 *
pause 1300
click menuscreentext 1 *
wait highsecurity_systemtitle 0
click highsecurity_systemtitle 0
wait useridscreen_code
check run Password_Breaker 1
pause 300
click useridscreen_code
wait useridscreen_code = rosebud
pause 200
click useridscreen_proceed
wait highsecurity_systemtitle 1
check trace
click highsecurity_systemtitle 1
wait retinascreen_strip
check run Retina_Printer 1
click svb_fullincrease 3
pause 300
check new retina choose
pause 300
click retinaprinter_print *
wait highsecurity_proceed
click retinaprinter_close *
click highsecurity_proceed
wait menuscreentext 2 *
check trace
pause 1300
click menuscreentext 2 *
wait newsedit_close
{{edit}}
wait msgbox_text = The story*
click msgbox_close
check trace
check new news leave
check new news report
date 7
pause 1000
check new news follow
"""
NAME = EDIT.format(story=1) + "click newsedit_newname\ntype Clair Patterson\nclick newsedit_change"

NEWS_WITHDRAWN = JOB.format(kind="withdraw", edit=EDIT.format(story=1) + "click newsedit_withdraw")

GAMES = {
    "withdraw": NEWS_WITHDRAWN,
    "name": JOB.format(kind="name", edit=NAME),
    "plant": JOB.format(kind="plant", edit="click newsedit_submit 0"),
    "jobs": "check new agent 5\ncheck new news many\ncheck new news duty\ncheck new news days\ncheck new news lost\ncheck new news tiers\n",
    "late": "check new agent 5\ncheck new news withdraw\ndate 8\npause 1000\ncheck new news late\n",
    "press": PRESS,
    "state": "check new press state\ncheck new press noticed\ncheck new press week\n",
    "duty": "check new agent 5\ncheck new retina duty\ncheck new retina gone\ncheck new retina time\ncheck new retina again\n",
    "sample": SAMPLE,
    "moved": "check new retina moved\n",
    "social": f"check new retina nomedical\n{SOCIAL}click retina_download\nwait msgbox_text = Copied*\nclick msgbox_close\n",
    "right": "check new agent 5\n" + PRINT.format(who="right", version=1, end="Finished", by="retinaprinter_print *") + "check new retina prints\n",
    "wrong": "check new agent 5\n" + PRINT.format(who="wrong", version=2, end="Access denied", by="retinaprinter_title *\nclick retinascreen_strip")
             + "check new retina prints\ncheck new retina leave\npause 1000\n",
}


@pytest.fixture(scope="module")
def games(tmp_path_factory):
    folder = tmp_path_factory.mktemp("news")
    with ThreadPoolExecutor(7) as pool:
        yield {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}


def test_editors_change_every_week_and_after_a_noticed_hack(games):
    editors, least, most, noticed, known = numbers(said(games["duty"].result()[0], "check duty")[0])
    assert editors == 12 and (least, most) == (7, 7)
    assert noticed == 1 and known == 0  # another one at once, and none is an agent or from a story


def test_scanner_wants_the_eye_at_every_visit(games):
    assert said(games["duty"].result()[0], "check again") == ["password 1, scanner 10"]


def test_editor_who_is_gone_is_replaced(games):
    lines = said(games["duty"].result()[0], "check gone")
    assert lines == ["jail yes, dead yes, no record yes, no person yes, editors 12"]


def test_time_of_the_printer(games):
    assert numbers(said(games["duty"].result()[0], "check steps")[0]) == pytest.approx([5400, 3375, 2250], rel=0.01)


def test_sample_comes_from_the_medical_database_only(games):
    assert said(games["sample"].result()[0], "check record") == ["medical, right person yes, sample yes", "social, right person yes, sample no"]


def test_record_on_the_screen_stays_the_same(games):
    """Medical, social security, criminal and academic database, and a page of InterNIC, while somebody comes and goes there."""
    assert said(games["moved"].result()[0], "check moved") == [f"{i} same, same, gone" for i in range(5)]


def test_no_room_for_the_sample(games):
    full, copied = (line.split(", ") for line in said(games["sample"].result()[0], "check files"))
    assert full == ["samples 0", "lost 0"]
    assert copied == ["samples 1", "size 2", "named yes", "lost 0"]


def test_world_without_the_medical_database_uses_social_security(games):
    assert said(games["social"].result()[0], "check record") == ["social, right person yes, sample yes"]


def test_printer_opens_only_the_right_eye(games):
    right, wrong = games["right"].result()[0], games["wrong"].result()[0]
    assert said(right, "check state") == ["open yes"] and said(wrong, "check state") == ["open no"]
    assert said(right, "check trace")[0].startswith("sleeps") and said(wrong, "check trace")[0].startswith("runs")


def test_print_is_kept_for_a_week(games, tmp_path):
    assert said(games["right"].result()[0], "check prints") == ["0"]  # version 1 forgets it
    report, home = games["wrong"].result()
    assert said(report, "check prints") == ["1"]
    later, _ = play_steps(tmp_path, "check new retina prints\ndate 6\npause 1000\ncheck new retina prints\n"
                                    "date 2\npause 1000\ncheck new retina prints\n", home, "later")
    assert said(later, "check prints") == ["1", "1", "0"]


def test_news_database_is_in_new_and_old_worlds(games, tmp_path, old_save):  # noqa: F811
    first, home = play_steps(tmp_path, "check new press state\n", old_save, "first")
    again, _ = play_steps(tmp_path, "check new press state\n", home, "again")
    for report in (games["state"].result()[0], first, again):
        computers, proxy, firewall, monitor, speed, listed = numbers(said(report, "check database")[0])
        assert computers == 1 and (proxy, firewall, monitor) == (3, 3, 3) and listed == 1
        assert speed == pytest.approx(10, rel=0.1)


def test_everybody_reads_editors_edit(games):
    # PRESS clicks on "Edit the news" before the login as well, and is still in the menu
    assert said(games["press"].result()[0], "check logs") == ["changed 1, withdrawn 1, submitted 1"]


def test_stories_are_changed_withdrawn_and_submitted(games):
    changed, withdrawn, submitted = said(games["press"].result()[0], "check stories")
    assert changed == "arrest names Clair Patterson, old name no, files story yes, plot story yes, planted 0"
    assert withdrawn == "arrest names Clair Patterson, old name no, files story no, plot story yes, planted 0"
    assert submitted == "arrest names Clair Patterson, old name no, files story no, plot story yes, planted 1"


def test_changed_news_stand_on_the_public_page(games):
    assert any(line.startswith("text") and "Nobody has seen the whale since." in line for line in games["press"].result()[0])


def test_story_that_expired_cannot_be_edited(games):
    assert games["press"].result()[0][-1].startswith("done")  # the page says so, see PRESS


def test_share_prices_do_not_move(games):
    assert said(games["press"].result()[0], "check shares") == ["moved 0"]


def test_editor_stays_while_the_player_is_there_and_goes_after_a_noticed_hack(games):
    report = games["state"].result()[0]
    assert said(report, "check week") == ["inside same, outside another"]
    assert said(report, "check noticed") == ["another"]


def test_thousand_news_jobs_can_be_done(games):
    line = said(games["jobs"].result()[0], "check news")[0]
    made, impossible, twice, oldest, withdraw, name, plant = numbers(line)
    assert made == 1000 and impossible == twice == 0
    assert oldest <= 13  # days, with a week on the list and a week for the job a story is still there
    assert min(withdraw, name) > 100 and plant > 250


@pytest.mark.parametrize("kind", ["withdraw", "name", "plant"])
def test_news_job_from_start_to_end(games, kind):
    report = games[kind].result()[0]
    agreed = numbers(said(report, "check agreed")[0])[0]
    assert said(report, "check report") == [f"yes, paid {agreed}, missions 0"]
    # The bypassed monitor sees nothing, the login of an administrator is always traced, and there is time for all of it
    assert [line.split(",")[0] for line in said(report, "check trace")] == ["sleeps", "runs", "runs", "runs"]
    assert said(report, "check follow") == ["1 more, about the right one yes"]


def test_editor_changes_during_the_job(games):
    assert said(games["jobs"].result()[0], "check duty") == ["database named yes, editor named no, done yes"]


def test_second_story_follows(games):
    assert said(games["jobs"].result()[0], "check days") == ["3 to 6, too long 0, unfilled 0"]


def test_lost_file_comes_again(games):
    assert said(games["jobs"].result()[0], "check lost") == ["before 1, kept 1, lost 2, same story yes"]


def test_late_news_job_has_failed(games):
    assert said(games["late"].result()[0], "check late") == ["missions 0, mails 1, change possible yes, paid 0"]


def test_news_jobs_have_their_share(games):
    shares = dict(numbers(line)[:2] for line in said(games["jobs"].result()[0], "check share"))
    assert 24 <= shares[5] <= 100 and 60 <= shares[7] <= 150  # wanted are 60 and 100, single runs differ by a third
