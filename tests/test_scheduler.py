"""The Task Scheduler gives the processor to the newest program, and shows it."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("scheduler")]
CHECK = "check world scheduler "


def run_it(name, version=1):
    return f"check run {name} {version}\npause 400\n"


SHARES = f"{CHECK}shares\n"
GAMES = {
    "one": (
        run_it("Trace_Tracker") + run_it("Task_Scheduler") + SHARES
        + run_it("Password_Breaker") + SHARES + "text taskscheduler_say *\npicture start\npause 2500\ntext taskscheduler_say *\npicture steady\n"
        + run_it("File_Viewer") + SHARES + f"{CHECK}close:File_Viewer\npause 400\n" + SHARES
        + run_it("Decypher") + SHARES
        + f"{CHECK}close:Decypher\npause 300\n" + SHARES + "text taskscheduler_say *\npicture quit\npause 2500\ntext taskscheduler_say *\n"
    ),
    "two": (
        run_it("Trace_Tracker") + run_it("Password_Breaker") + run_it("Dictionary_Hacker") + run_it("Task_Scheduler", 2) + SHARES
        + run_it("Decypher") + SHARES
        + f"{CHECK}work:Password_Breaker\n{CHECK}close:Decypher\npause 400\n" + SHARES  # the one that has something to do
        + f"{CHECK}close:Dictionary_Hacker\npause 400\n" + SHARES
        + f"{CHECK}close:Password_Breaker\npause 400\n" + SHARES
    ),
    "hand": (
        run_it("Task_Scheduler") + run_it("Task_Scheduler") + f"{CHECK}count\n" + run_it("Task_Scheduler", 2) + f"{CHECK}count\n"
        + run_it("Task_Scheduler", 1) + f"{CHECK}count\n"
        + run_it("Password_Breaker") + run_it("Dictionary_Hacker") + SHARES
        + "click svb_increase 1\npause 1500\n" + SHARES + "text taskscheduler_say *\n"
        + "click taskscheduler_close *\ngone taskscheduler_title *\n" + run_it("Decypher") + SHARES
    ),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("scheduler")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name: played[name].result()[0]


def shares(report):
    return said(report, "check scheduler shares")


def says(report):
    return [line.split(" = ", 1)[1] for line in report if line.startswith("text taskscheduler_say")]


def test_the_newest_program_gets_nearly_everything(run):
    """What only has to be there gets nothing, and the scheduler itself takes nothing."""
    assert shares(run("one"))[:5] == [
        "Trace_Tracker 100",
        "Trace_Tracker 10, Password_Breaker 90",
        "Trace_Tracker 5, Password_Breaker 90, File_Viewer 5",
        "Trace_Tracker 10, Password_Breaker 90",
        "Trace_Tracker 5, Password_Breaker 5, Decypher 90",
    ]


def test_v1_shares_equally_when_that_program_ends(run):
    assert shares(run("one"))[5] == "Trace_Tracker 50, Password_Breaker 50"


def test_v2_goes_on_with_the_next_one(run):
    started, newest, working, other, last = shares(run("two"))
    assert started == "Trace_Tracker 33, Password_Breaker 33, Dictionary_Hacker 33"
    assert newest == "Trace_Tracker 3, Password_Breaker 3, Dictionary_Hacker 3, Decypher 90"
    assert working == "Trace_Tracker 5, Password_Breaker 90, Dictionary_Hacker 5"
    assert other == "Trace_Tracker 10, Password_Breaker 90"
    assert last == "Trace_Tracker 100"


def test_window_tells_what_happens(run):
    assert says(run("one")) == ["Password Breaker started", "Password Breaker: 90%", "Decypher closed", "Shared equally"]


def test_only_one_runs_and_the_newer_one_stays(run):
    assert said(run("hand"), "check scheduler count") == ["1, version 1", "1, version 2", "1, version 2"]


def test_the_hand_of_the_player_wins(run):
    before, after, without = shares(run("hand"))
    assert before == "Password_Breaker 10, Dictionary_Hacker 90"
    breaker, hacker = (int(share.split()[1]) for share in after.split(", "))
    assert breaker >= 25 and hacker <= 75
    assert says(run("hand")) == ["Set by hand"]
    assert not without.endswith(" 90")  # as without the program
