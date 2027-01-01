"""ARP Poisoner, ARP Guard and the jobs that collect traffic in local networks."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("harvest-lan")]


def run(tier):
    """A job from start to end. The way through the network is given, the rest is played."""
    version = {6: 2, 8: 3}[tier]
    visit = f"""
check new lan open
wait lan_background
check run ARP_Poisoner {version}
pause 300
check new lan aim
wait arppoisoner_progress * = Link open*
"""
    return f"""
check new agent {tier}
check new lan accept{tier}
{visit}check run Packet_Sniffer {version}
wait packetsniffer_go *
click packetsniffer_go *
wait packetsniffer_status * = Collecting*
check trace
picture open
pause 12000
check new lan password
check trace
check new lan leave
pause 1000
date 4
pause 3000
{visit}wait packetsniffer_collect *
click packetsniffer_collect *
wait packetsniffer_status * = Copied*
pause 4500
click packetsniffer_remove *
wait packetsniffer_go *
check trace
check new lan leave
check new lan report
"""


GAMES = {
    "six": run(6),
    "eight": run(8),
    "rules": "check new agent 8\ncheck new lan seconds\ncheck new lan jobs\ncheck new lan tiers\ncheck new lan names\ncheck new lan gone\n",
    "levels": "check new agent 8\ncheck new lan levels\npause 500\ncheck new lan try1\npause 500\ncheck new lan tried\n"
              "check new lan try2\npause 500\ncheck new lan tried\ncheck new lan try3\npause 500\ncheck new lan tried\n",
    "over": "check new agent 8\ncheck new lan over\npause 3000\ncheck new lan admin\ncheck new lan scan\n"
            "wait lanscan_progress * = ARP Guard*\ncheck new lan leave\n",
}


@pytest.fixture(scope="module")
def games(tmp_path_factory):
    folder = tmp_path_factory.mktemp("networks")
    with ThreadPoolExecutor(5) as pool:
        yield {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}


@pytest.mark.parametrize("game", ["six", "eight"])
def test_lan_harvest_from_start_to_end(games, game):
    report = games[game].result()[0]
    agreed = numbers(said(report, "check agreed")[0])[0]
    line = said(report, "check report")[0]
    paid, missions = numbers(line)
    assert line.startswith("yes") and missions == 0
    assert paid == agreed or paid == pytest.approx(agreed * 1.15, abs=1)  # the client had ordered 3 GB, and got 4
    assert said(report, "check main server") == ["never"]
    assert len(said(report, "check trace")) == 3 and all(line.startswith("sleeps") for line in said(report, "check trace"))


def test_password_comes_over_the_link(games):
    assert said(games["six"].result()[0], "check password") == ["known"]  # at level 2 every system has one


def test_poisoner_follows_the_levels(games):
    tried = said(games["levels"].result()[0], "check tried")
    assert tried == ["version 1: yes no no", "version 2: yes yes no", "version 3: yes yes yes"]


def test_time_of_the_link(games):
    assert numbers(said(games["rules"].result()[0], "check seconds")[0]) == [40, 60, 90, 20, 30, 45]


def test_administrator_comes_when_it_is_over(games):
    assert said(games["over"].result()[0], "check admin") == ["before 0, after 1, link closed"]


def test_lan_jobs_name_a_system_of_the_right_level(games):
    six, eight = said(games["rules"].result()[0], "check network jobs")
    assert numbers(six)[:5] == [6, 200, 0, 2, 2]  # made, impossible, least and greatest level
    assert numbers(eight)[:5] == [8, 200, 0, 3, 3]
    assert numbers(six)[6] <= 64 and numbers(eight)[5] >= 65 and numbers(eight)[6] <= 71


def test_harvest_is_offered_in_tiers_6_and_8(games):
    for line in said(games["rules"].result()[0], "check tier"):
        _, found, made = numbers(line)
        assert made > 250 and 0.04 < found / made < 0.40


def test_systems_of_a_kind_have_numbers(games):
    assert said(games["rules"].result()[0], "check names") == ["different yes, single without a number yes"]


def test_network_that_is_gone_ends_the_job(games):
    assert said(games["rules"].result()[0], "check gone") == ["missions 0, mails 1, sniffers 0"]
