"""One click on the list of links connects over the route that was saved, if the player wants it."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("savedroute")]
ROUTE = "check address route "
BUTTON = "text links_route\n"
# The links of a new agent from above: a company, Uplink Laboratories, Internal Services, the bank, two credits machines, InterNIC, the public server
BANK, INTERNIC = 3, 6
SKIP = "click dontruntutorial *\npause 1500\n"
OPEN = "pause 2500\n"
GAMES = {
    "none": f"{SKIP}{BUTTON}click links_route\nwait msgbox_text = Make a route*\nclick msgbox_close\npause 300\n{BUTTON}",
    "on": f"{SKIP}{ROUTE}save\npause 500\n{BUTTON}click links_route\npause 300\n{BUTTON}picture route\nclick linksscreen_link {BANK}\n{OPEN}{ROUTE}state\n"
          f"{ROUTE}leave\npause 1500\n{BUTTON}click linksscreen_link {INTERNIC}\n{OPEN}{ROUTE}state\n{ROUTE}leave\npause 1500\n"
          f"click links_route\npause 300\n{BUTTON}click linksscreen_link {BANK}\npause 4000\n{ROUTE}state\n{ROUTE}leave\npause 1500\nclick links_route\npause 300\n{BUTTON}",
    "own": f"{SKIP}{ROUTE}save\n{ROUTE}own\npause 500\nclick links_route\npause 300\n{ROUTE}press\npause 4000\n{ROUTE}state\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("savedroute")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def captions(report):
    return [line.split(" = ", 1)[1] for line in report if line.startswith("text links_route")]


def test_nothing_saved_means_nothing_to_switch(run):
    assert captions(run("none")) == ["No saved route", "No saved route"]


def test_button_says_what_a_click_does(run):
    assert captions(run("on")) == ["Saved route: off", "Saved route: on (3)", "Saved route: on (3)", "Saved route: off", "Saved route: on (3)"]


def test_click_uses_the_saved_route(run):
    """Every hop once, also when the target is one of them, and straight again when it is switched off."""
    over, hop, straight = said(run("on"), "check address route")
    assert over.startswith("connected: 208.77.188.101 128.185.0.1 128.185.0.8 ") and len(over.split()) == 5
    assert hop == "connected: 128.185.0.1 128.185.0.8 208.77.188.101"
    assert straight.startswith("connected: ") and len(straight.split()) == 2


def test_own_gateway_is_dialled_straight(run):
    """Nobody hides from their own computer."""
    line = said(run("own"), "check address route")[0]
    assert line.startswith("connected: ") and len(line.split()) == 2


def test_switch_is_saved(run, tmp_path):
    report, _ = play_steps(tmp_path, f"pause 1500\n{BUTTON}", before=run("on", home=True), name="again")
    assert captions(report) == ["Saved route: on (3)"]
