"""PC Secure: a lock, a firewall, a vault and a trace on whoever is in the gateway. And a decoy for them to take."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("pcsecure")]
CHECK = "check target secure "
ROWS = {
    "HUD_PcSecure 1": (15000, 4),
    "PC_Firewall 1": (8000, 2),
    "PC_Firewall 2": (18000, 3),
    "PC_Firewall 3": (35000, 3),
    "PC_Vault 1": (12000, 2),
    "PC_Vault 2": (26000, 3),
    "PC_TraceBack 1": (10000, 2),
    "PC_TraceBack 2": (22000, 3),
    "PC_TraceBack 3": (40000, 4),
    "Decoy_Maker 1": (6000, 1),
}
GAMES = {
    "parts": "".join(f"{CHECK}{step}\n" for step in ("shop", "memory", "seconds", "odds", "good", "cut", "off", "unlock")),
    "vault": "".join(f"{CHECK}{step}\n" for step in ("vault:1", "vault:2", "gateway", "decoy", "reports", "again", "room", "one")),
    "panel": (
        f"{CHECK}equip\npause 1500\nclick hud_pcsecure\npause 2500\npicture pcsecure\n{CHECK}panel\nclick hud_pcsecure\npause 1500\n"
        f"{CHECK}attack\npause 4000\nclick hud_pcsecure\npause 2500\npicture pcsecure-attack\n{CHECK}panel\n"
    ),
    "saved": f"{CHECK}prepare\n{CHECK}show\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("pcsecure")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def test_shop_rows(run):
    rows = dict(line.split(";", 1) for line in said(run("parts"), "check secure row"))
    assert {name: tuple(numbers(rest)) for name, rest in rows.items()} == ROWS


def test_programs_need_the_panel(run):
    assert said(run("parts"), "check secure shop") == ["without the panel refused, with it sold"]


def test_parts_need_the_program_in_the_memory(run):
    assert said(run("parts"), "check secure memory") == [
        "without programs: lock 20, firewall 0, vault 0, trace no",
        "with programs: lock 20, firewall 20, vault 4, trace yes",
        "without the panel: lock 0, firewall 0, vault 0, trace no",
    ]


def test_seconds_of_lock_and_firewall(run):
    """Shortest attacks of 300 each. 60 without anything."""
    assert said(run("parts"), "check secure seconds") == ["60 80 100 120 140"]


@pytest.mark.parametrize("rating, version", [(7, 1), (10, 2), (13, 3)])
def test_traceback_works_in_8_of_10(run, rating, version):
    """1000 attacks, only the lock, never cut."""
    share = numbers(said(run("parts"), f"check secure odds {rating}:")[0])[0]
    assert 75 <= share <= 90, version


def test_good_equipment_is_faster_than_the_thief(run):
    """With PC_Firewall v2 as well it is done before anything is taken."""
    assert numbers(said(run("parts"), "check secure good")[0])[0] >= 95


def test_name_stays_after_cutting(run):
    assert said(run("parts"), "check secure cut") == [
        "too early: trail closed, no name",
        "in time: trail open, name and address, nothing taken",
    ]


def test_parts_can_be_switched_off(run):
    assert said(run("parts"), "check secure off") == ["firewall 40 0, trace yes no"]


def test_unlocking_mail_at_experienced(run):
    assert said(run("parts"), "check secure unlock") == ["1 mail, HUD_PcSecure 15000, day 9 locked, day 10 open"]


@pytest.mark.parametrize("version, places", [(1, 4), (2, 8)])
def test_vault_holds_4_and_8(run, version, places):
    """What is in it is never taken in 200 thefts. One more is refused."""
    assert said(run("vault"), f"check secure vault:{version}") == [f"{places} places, the next refused, 0 of 200 from the vault"]


def test_new_gateway_keeps_vault_and_parts(run):
    assert said(run("vault"), "check secure gateway") == ["vault 2 then 2, panel yes, firewall 20"]


def test_decoy_is_all_they_take(run):
    assert said(run("vault"), "check secure decoy") == ["made, decoy, nothing else"]


def test_decoy_reports_after_6_hours(run):
    assert said(run("vault"), "check secure reports") == ["after 5 hours 0, after 7 hours 1, the address of their computer"]


def test_same_agent_falls_for_it_once_in_60_days(run):
    assert said(run("vault"), "check secure again") == ["same files, another decoy, same after 65 days decoy"]


def test_no_room_for_a_decoy(run):
    assert said(run("vault"), "check secure room") == ["no room, nothing lost"]


def test_only_one_decoy_at_a_time(run):
    assert said(run("vault"), "check secure one") == ["refused, 1 decoy"]


def test_grey_icon_becomes_the_panel(run):
    quiet, attacked = said(run("panel"), "check secure panel")
    assert quiet == "open, icon pcs.png, Nobody is connected, 3 parts"
    assert attacked.startswith("open, icon pcs.png, Somebody is connected")


def test_everything_survives_saving(run, tmp_path):
    before = said(run("saved"), "check secure show")
    again = play_steps(tmp_path, f"{CHECK}show\n", run("saved", home=True), "pcsecure-again")[0]
    assert before == ["firewall off, trace on, vault 2, panel yes, 1 fooled, 1 decoy"]
    assert said(again, "check secure show") == before
