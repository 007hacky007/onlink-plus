"""The address that the world sees of the player, and what stands in between."""

import re
import time
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import old_save, play_steps, said  # noqa: F401  (a fixture)
from tests.test_improved import NEW_GAME
from tests.test_play import play

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("address")]
OVER = "pause 500\nquit\n"  # the gateway is gone, so nobody can leave as usual


def own(*steps):
    return "".join(f"check address own {step}\n" for step in steps)


def review(*steps):
    return "".join(f"check address review {step}\n" for step in steps)


WALK = own("stand") + "".join(own(f"show{i}") + "pause 400\n" for i in range(42))
LASTING = {"first": own("is", "logs", "typed", "nobody", "sees", "counts") + "check satellite dish seenas\n", "walk": own("stand") + "picture top\n" + WALK[len(own("stand")):], "saved": own("save"),
           "probe": review("probe", "thief", "closed"), "dead": review("lookup", "dead"),
           "hover": own("show7") + "pause 500\n" + review("hover") + "pause 500\npicture hover\n", "force": review("force") + "pause 500\npicture force\n",
           "second": own("is", "steps", "mail")}  # long after the first one, see below
ENDING = {"fresh": own("fresh"), "switching": own("switching"), "taken": own("taken"), "connected": own("connected")}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("address")
    with ThreadPoolExecutor(5) as pool:
        played = {}
        for name, steps in LASTING.items():
            played[name] = pool.submit(play_steps, folder, steps, name=name)
            time.sleep(1.1)  # games that begin in the same second get the same world
        played |= {name: pool.submit(play, folder, name, NEW_GAME + steps + OVER) for name, steps in ENDING.items()}
    return lambda name, home=False: played[name].result()[home]


def told(run, name, start):
    return said(run(name), f"check address {start}")


def test_new_agents_have_an_address_each(run):
    first, second = told(run, "first", "is")[0], told(run, "second", "is")[0]
    assert first != second
    for address in (first, second):
        assert re.fullmatch(r"\d+\.\d+\.\d+\.\d+", address) and not address.startswith("127.")


def test_old_agent_gets_one(old_save, tmp_path):
    log, home = play_steps(tmp_path, own("is", "nowhere"), before=old_save, name="old")
    again, _ = play_steps(tmp_path, own("is"), before=home, name="again")
    address = said(log, "check address is")
    assert not address[0].startswith("127.") and said(again, "check address is") == address
    assert said(log, "check address nowhere:") == ["0 of many"]


@pytest.mark.parametrize("hops", [0, 1, 3])
def test_logs_name_the_address(run, hops):
    line = next(line for line in told(run, "first", "logs") if line.startswith(f"{hops} hops: "))
    assert line.split(", top")[0] == f"{hops} hops: target ok, closed ok, first hop main, own log main"


def test_top_of_the_screen(run):
    assert told(run, "first", "top") == ["away ok", "0 hops ok", "1 hops ok", "3 hops ok"]


def test_nobody_sees_a_dish(run):
    assert said(run("first"), "check satellite seenas") == ["open, Seen as radio, 2 places"]


@pytest.mark.parametrize("way,wanted", [
    ("denial", "same, known, log leads to the player, number new"),
    ("console with logs", "same, known, log leads to the player, number same"),
    ("console without logs", "new, nowhere, log leads to nobody, number new"),
    ("upgrade", "new, nowhere, log leads to nobody, number new"),
    ("self destruct", "new, nowhere, log leads to nobody, number new"),
    ("revelation", "new, nowhere, log leads to nobody, number new"),
])
def test_new_address(run, way, wanted):
    assert f"{way}: {wanted}" in told(run, "fresh", "fresh")


def test_address_typed_by_hand(run):
    assert told(run, "first", "typed") == [
        "dialled: at home, page This is you", "over the route: at home, page This is you",
        "elsewhere: 0 new links, 1 on the route, 1 places, computer found, traceroute 5 lines over 6 places",
        "delay as from home"]


def test_nobody_else_gets_it(run):
    assert told(run, "first", "nobody else:") == ["0 the same, 0 taken"]


def test_127_is_nowhere(run):
    """The driver reads everything that is drawn, in this and in every other game of the tests."""
    assert not said(run("walk"), "shows 127.0.0.1:")


@pytest.mark.parametrize("case,wanted", [
    ("nothing", "main, log main, hops "), ("auxiliary", "auxiliary, log auxiliary, hops auxiliary;"), ("router", "router, log router, hops router;"),
    ("both", "router behind, log router behind, hops auxiliary;router behind;"), ("router behind", "auxiliary, log auxiliary, hops auxiliary;"),
])
def test_what_the_world_sees(run, case, wanted):
    assert f"{case}: {wanted} own log main" in told(run, "first", "sees")


def test_fixed_hop_costs_one_step(run):
    lines = told(run, "second", "steps")
    assert [line.split(", tracker")[0] for line in lines] == [
        "0 fixed: 5 places, longer by 0 of a hop", "1 fixed: 6 places, longer by 1 of a hop", "2 fixed: 7 places, longer by 2 of a hop"]
    assert [line.split("end ")[1] for line in lines] == ["Trace: 75%", "Trace: 80%", "Trace: 83%"]  # the next step is the last


def test_nothing_else_counts_them(run):
    assert told(run, "first", "counts") == ["the same"]


def test_switching_clears_nothing(run):
    assert told(run, "switching", "switched:") == ["line cut, closed by auxiliary, sees main, log leads to the player"]


def test_destroying_it_does(run):
    assert told(run, "switching", "destroyed:") == ["sees main, log leads to nobody, old one nowhere, goes on"]


def test_police_take_the_router(run):
    assert told(run, "taken", "router taken:") == [
        "goes on after 181 minutes, old gateway 0, router 1, log led to the player, sees main, old one nowhere, cut"]


@pytest.mark.parametrize("case,wanted", [
    ("fine", "0, no time, -, clock fast"), ("legal", "1, 3 hours, says where, clock normal"),
    ("tactical", "1, 5 minutes, says where, clock normal"), ("old logs", "0, no time, -, clock fast"),
])
def test_mail_after_a_live_trace(run, case, wanted):
    assert f"{case}: {wanted}" in told(run, "second", "mail")


def test_changes_while_connected(run):
    assert told(run, "connected", "connected") == [
        "self destruct: cut, log leads to nobody", "auxiliary with router: cut, nowhere, log leads to nobody"]


def test_saved_inside_a_fixed_hop(run, tmp_path):
    line = told(run, "saved", "save")[0]
    log, _ = play_steps(tmp_path, own("saved"), before=run("saved", home=True), name="loaded")
    loaded = said(log, "check address saved")[0]
    assert line.startswith("3 of 5, ")
    assert loaded.split(", ")[1:4] == line.split(", ")[1:4]  # the addresses, and the line is closed when a game begins


def test_address_of_a_lost_router_is_no_link(run):
    """A link that leads nowhere would end the game at every login."""
    assert told(run, "dead", "lookup") == ["0 dead links"]


def test_save_with_a_dead_link_is_healed(run, tmp_path):
    report, _ = play_steps(tmp_path, review("healed") + own("show7") + "pause 500\n", before=run("dead", home=True), name="healed")
    assert said(report, "check address healed") == ["0 dead links of many"]


@pytest.mark.parametrize("game", ["hover", "force", "probe"])
def test_127_is_not_in_the_corners(run, game):
    """Under the mouse on the map, in PC Force at home, and in mails."""
    assert not said(run(game), "shows 127.0.0.1:")


def test_probe_of_the_own_address(run):
    assert told(run, "probe", "probe") == ["gateway: as typed", "router: as typed"]


def test_logs_of_a_thief_name_the_address(run):
    assert told(run, "probe", "thief") == ["gateway: as the world sees it", "router: as the world sees it"]


def test_page_without_a_job_ends_with_a_mail(run):
    assert told(run, "probe", "closed:") == ["0 pages, a mail"]
