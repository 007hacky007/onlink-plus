"""The Terminal Server: all gateways on one panel, files that move between them, and a second line."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("terminal")]
CHECK = "check target terminal "
OPEN = "click hud_terminal\npause 2500\n"
GAMES = {
    "files": "".join(f"{CHECK}{step}\n" for step in ("shop", "move", "refuse", "waits", "line", "tasks", "visits", "lost")),
    "panel": (
        f"{CHECK}equip:1\npause 1500\n{OPEN}picture one\n{CHECK}panel\n"
        f"{CHECK}equip:2\npause 2500\npicture two\n{CHECK}panel\n{CHECK}click\npause 1500\npicture moving\npause 7000\n{CHECK}clicked\n"
        f"{CHECK}equip:5\npause 2500\npicture five\n{CHECK}panel\n{OPEN}{CHECK}panel\n{OPEN}{CHECK}lines\n"
    ),
    "saved": f"{CHECK}prepare\n{CHECK}show\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("terminal")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def test_shop_sells_it(run):
    assert said(run("files"), "check terminal shop") == ["type 11, 25000 credits, 3 GB, bought, no longer in the list"]


def test_moves_a_file(run):
    """A second for each GB. The same version and contents, once, and not in the vault any more."""
    assert said(run("files"), "check terminal move") == ["3 GB: after 2 seconds here, after 3 there, the same"]


def test_refuses(run):
    assert said(run("files"), "check terminal refuse") == [
        "running: File_Copier is running, all there",
        "room: No room, all there",
        "visitor: Somebody is connected, all there",
        "second: Another file is on its way, all there",
        "same: It is there already, all there",
    ]


def test_waits_for_whoever_comes_in_between(run):
    """And a file that is deleted on the way, or finds no room any more, does no harm."""
    assert said(run("files"), "check terminal waits") == ["with a visitor here, without there", "deleted: nothing moves", "full: stays here"]


def test_second_gateway_takes_over_the_line(run):
    assert said(run("files"), "check terminal line") == ["1 gateway: line cut", "2 gateways: line open", "without the panel: line cut"]


def test_every_task_stays_somewhere(run):
    """100 moves and cuts, and one gateway lost."""
    assert said(run("files"), "check terminal tasks") == ["0 wrong, 0 wrong after the loss"]


def test_visits_disappear_after_30_days(run):
    assert said(run("files"), "check terminal visits") == ["2 and 1, after 25 days 2 and 1, after 35 days 0 and 0"]


def test_lost_gateway_ends_the_move(run):
    assert said(run("files"), "check terminal lost") == ["target: file here", "source: nothing moves"]


def test_grey_icon_becomes_the_panel(run):
    one, two, five, closed = said(run("panel"), "check terminal panel")
    assert one == "open, icon terminal.png, 1 gateway"
    assert two == "open, icon terminal.png, 2 gateways"
    assert five == "open, icon terminal.png, 5 gateways"
    assert closed == "closed, icon terminal.png, 0 gateways"


def test_no_line_is_too_long_for_a_small_screen(run):
    """Whatever the tasks. A line that wraps hides who is connected."""
    assert numbers(said(run("panel"), "check terminal lines")[0])[0] <= 31


def test_click_on_file_and_gateway_moves_it(run):
    assert said(run("panel"), "check terminal clicked") == ["Records 1 there"]


def test_move_survives_saving(run, tmp_path):
    before = said(run("saved"), "check terminal show")
    again = play_steps(tmp_path, f"{CHECK}show\n{CHECK}arrive\n", run("saved", home=True), "terminal-again")[0]
    assert before == ["Records 1 on its way from 0 to 1"]
    assert said(again, "check terminal show") == before
    assert said(again, "check terminal arrive") == ["Records 1 there"]
