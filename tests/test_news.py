"""Retina Scanner and Printer, the International News Database and the jobs with its stories.

Checks that do not disturb each other share a game, and the games run side by side.
"""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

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

GAMES = {
    "duty": "check new agent 5\ncheck new retina duty\ncheck new retina gone\ncheck new retina time\n",
    "sample": SAMPLE,
    "social": f"check new retina nomedical\n{SOCIAL}click retina_download\nwait msgbox_text = Copied*\nclick msgbox_close\n",
    "right": "check new agent 5\n" + PRINT.format(who="right", version=1, end="Finished", by="retinaprinter_print *") + "check new retina prints\n",
    "wrong": "check new agent 5\n" + PRINT.format(who="wrong", version=2, end="Access denied", by="retinaprinter_title *\nclick retinascreen_strip")
             + "check new retina prints\ncheck new retina leave\npause 1000\n",
}


@pytest.fixture(scope="module")
def games(tmp_path_factory):
    folder = tmp_path_factory.mktemp("news")
    with ThreadPoolExecutor(6) as pool:
        yield {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}


def test_editors_change_every_week_and_after_a_noticed_hack(games):
    editors, least, most, noticed, known = numbers(said(games["duty"].result()[0], "check duty")[0])
    assert editors == 12 and (least, most) == (7, 7)
    assert noticed == 1 and known == 0  # another one at once, and none is an agent or from a story


def test_editor_who_is_gone_is_replaced(games):
    lines = said(games["duty"].result()[0], "check gone")
    assert lines == ["jail yes, dead yes, no record yes, no person yes, editors 12"]


def test_time_of_the_printer(games):
    assert numbers(said(games["duty"].result()[0], "check steps")[0]) == pytest.approx([5400, 3375, 2250], rel=0.01)


def test_sample_comes_from_the_medical_database_only(games):
    assert said(games["sample"].result()[0], "check record") == ["medical, right person yes, sample yes", "social, right person yes, sample no"]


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
