"""What can be found in the sky, and never is needed for a job."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitesecrets")]
CHECK = "check satellite secret "


def steps(*names):
    return "".join(f"{CHECK}{name}\n" for name in names)


GAMES = {
    "sky": steps("noname", "numbers", "pictures", "sheet", "ship")
    + steps("show")
    + "pause 1500\npicture sheet-of-paper\n"
    + steps("domains"),
    "lantern": steps("memory", "upload", "seized", "thief", "entry", "once", "prototypes"),
    "saved": steps("save"),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("secrets")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in GAMES.items()}
    return lambda name: played[name.split()[0]].result()[int(name.endswith("home"))]


def test_signal_without_a_name_becomes_a_place(run):
    assert said(run("sky"), "check satellite noname") == ["signal without a name, not on the map, then a name of its own, on the map"]


def test_number_station_gives_the_login(run):
    """With a pass that was rented for another satellite, SDR_Tuner v2 and a recorder."""
    heard, digits, note, works = said(run("sky"), "check satellite numbers")[0].split(";")
    assert heard == "v1 no, v2 yes" and digits == "the digits are the code"
    assert note == "can be copied to the notes" and works == "opens the spy satellite"


def test_pictures_of_others(run):
    """About one in three has something to tell, half of these a ship and half a sheet of paper, and there are new ones with every key."""
    made, ships, sheets, changed = numbers(said(run("sky"), "check satellite pictures")[0])
    assert made >= 400
    assert 11 <= ships * 100 / made <= 22 and 11 <= sheets * 100 / made <= 22
    assert changed == 1


def test_sheet_of_paper_is_a_login(run):
    assert said(run("sky"), "check satellite sheet") == ["a platform, login works, seen: 1"]


def test_ship_names_a_consignment(run):
    """It can be redirected, and somebody pays for it, once."""
    line, sum_ = said(run("sky"), "check satellite ship")[0].split(";")
    assert line == "waits for days, paid, one mail, and not again"
    assert 3000 <= int(sum_) <= 6000


def test_lantern_memory(run):
    messages, known, free = numbers(said(run("lantern"), "check satellite memory")[0])
    assert messages == 4 and known >= 2 and free == 10


def test_lantern_keeps_files(run):
    """10 GigaQuads go up there, and neither the police nor a thief gets them."""
    log = run("lantern")
    assert said(log, "check satellite upload") == ["there"]
    assert said(log, "check satellite seized") == ["still there"]
    assert said(log, "check satellite thief") == ["still there"]


def test_lantern_leads_to_a_prototype(run):
    log = run("lantern")
    assert said(log, "check satellite entry") == ["nothing at first, then a prototype, where it is, can be copied to the notes"]
    assert said(log, "check satellite once") == ["found: the same text, lost: another one"]


def test_one_in_three_prototypes(run):
    """In a place without a cable, for somebody with an SDR_Tuner."""
    without, with_tuner, hint = numbers(said(run("lantern"), "check satellite prototypes")[0])
    assert without == 0 and 75 <= with_tuner <= 126 and hint == 1


def test_secrets_are_saved(run, tmp_path):
    line = said(run("saved"), "check satellite save")
    log, _ = play_steps(tmp_path, steps("loaded"), before=run("saved home"))
    assert line and said(log, "check satellite loaded") == line


def test_mail_address_has_one_dot(run):
    """Candela Tech. has written from candelatech..net."""
    assert said(run("sky"), "check satellite domains") == ["candelatech.net, every address has one dot, all are different"]
