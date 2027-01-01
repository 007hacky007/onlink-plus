"""Everything that is hostile to the player, seen as a whole: what it costs, what it brings, and that nobody loses their agent."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said
from tests.test_balance import DATA

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("together")]
CHECK = "check target all "
KINDS = ("blacklist", "bounty", "race", "talk", "framing", "break-in", "trap")
NEW = KINDS[4:]
GAMES = {
    "careers": "check target affairs careers:0\ncheck target affairs careers:1\n",
    "loss": f"{CHECK}loss\n",
    "ends": f"{CHECK}ends\n{CHECK}signs\n",
    "month": "check address all begin\n" + 30 * "date 1\npause 700\ncheck address all day\n" + "check address all end\n",
}
DAYS, JOBS = 60, 30


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("together")
    with ThreadPoolExecutor(4) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


@pytest.fixture(scope="module")
def careers(run):
    """How often each kind comes in 60 days: without enemies, and with four of them. 1000 careers of 200 days each."""
    lines = [numbers(line.split(";")[-1]) for line in said(run("careers"), "check affairs careers")]
    return [dict(zip(KINDS, (count / 1000 * DAYS / 200 for count in line), strict=True)) for line in lines]


@pytest.fixture(scope="module")
def loss(run):
    """Mean of 60 of each, ignored by an agent with the money of ten jobs: credits, and the price of the programs that are gone."""
    lines = [line.split(": ") for line in said(run("loss"), "check all loss")]
    found = {kind: numbers(text) for kind, text in lines}
    assert found["break-in"][0] > 0
    assert set(found) == {*NEW, "job"}
    return {kind: values[0] for kind, values in found.items()}


@pytest.mark.parametrize("enemies", [0, 1])
def test_ignoring_everything_costs_5_percent_at_most(careers, loss, enemies):
    cost = sum(careers[enemies][kind] * loss[kind] for kind in NEW)
    assert 0 < cost <= 0.05 * JOBS * loss["job"]


@pytest.mark.parametrize("enemies", [0, 1])
def test_dealing_with_everything_earns_up_to_10_percent_more(careers, enemies):
    """Every one of the new kinds leaves a proof, and sold it brings more than the two other things one can do with it."""
    sold = int(re.search(r"#define PROOF_SOLD_PERCENT (\d+)", (DATA / "data.h").read_text(encoding="latin-1"))[1]) / 100
    assert 0 < sum(careers[enemies][kind] for kind in NEW) * sold <= 0.10 * JOBS


def test_no_affair_ends_a_career(run):
    """Each ignored for 40 days by somebody with 100 credits."""
    lines = said(run("ends"), "check all ends")
    assert lines == [f"{kind}: seizures 0, arrests 0, fines 0, no debt, free, gateway there" for kind in KINDS]


def test_month_with_everything_at_once(run):
    """Two gateways, a router, a false page, a sniffer and a rented pass."""
    begin, end = (said(run("month"), f"check address all {word}:")[0] for word in ("begin", "end"))
    assert begin == "2 gateways, 1 pages, 1 sniffers, 1 rents"
    assert end.startswith("goes on, address the same, 2 gateways, router there, at most ") and numbers(end)[-1] <= 1


@pytest.mark.parametrize("tools", ["without", "with"])
def test_sign_before_harm(run, tools):
    """A mail or a window, before anything is lost, whatever the player owns."""
    lines = dict(line.split(": ") for line in said(run("ends"), f"check all signs {tools}"))
    assert set(lines) == set(KINDS)
    for kind, text in lines.items():
        assert text in ("sign first", "no harm", "impossible"), kind
    assert lines["framing"] == ("sign first" if tools == "with" else "impossible") and lines["break-in"] == "sign first"


NEEDED = {  # the rating at which somebody needs it
    "Record_Monitor": [6], "Traceroute": [6], "HUD_PcSecure": [7], "PC_Firewall": [7, 10, 13], "PC_Vault": [7, 10],
    "PC_TraceBack": [7, 10, 13], "Decoy_Maker": [7], "HUD_TerminalServer": [7],
}


@pytest.mark.parametrize("program", NEEDED)
def test_new_programs_cost_4_jobs_at_most(program):
    pay = int(re.search(r"PAYMENT_MISSION_STEALFILE\s+(\d+)", (DATA / "data.h").read_text(encoding="latin-1"))[1])
    costs = re.findall(rf'"{program}",\s*\d+,\s*(\d+),', (DATA / "data.cpp").read_text(encoding="latin-1"))
    assert len(costs) == len(NEEDED[program])
    for cost, rating in zip(costs, NEEDED[program], strict=True):
        assert int(cost) <= 4 * pay * rating
