"""Small things that were left open: pages without a text, times that were missing, and words."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("looseends")]
GAMES = {
    "counter": "check address end counter\npause 500\npicture counter\n",
    "rest": "".join(f"check address end {step}\n" for step in ("reactor", "statement", "released", "tip", "catalogue")),
}
KINDS = ("Firewall", "Vault", "Trace Back", "Decoy files", "Record Monitor")


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("looseends")
    with ThreadPoolExecutor(2) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name: played[name].result()[0]


def test_counter_measures_lists_what_protects(run):
    pages = dict(line.split(";", 1) for line in said(run("counter"), "check address counter"))
    assert pages["none"] == "Nothing protects this gateway."
    assert pages["some"] == "|".join(f"{kind}: {state}" for kind, state in zip(KINDS, ("active", "active", "off", "off", "off")))
    assert pages["more"] == "|".join(f"{kind}: {state}" for kind, state in zip(KINDS, ("active", "off", "active", "active", "active")))


def test_source_reactor_has_a_page(run):
    page = said(run("rest"), "check address reactor")[0]
    assert "Todo" not in page and "Free Software Incentive" in page and len(page) >= 80


def test_first_file_of_the_catalogue_takes_time(run):
    """What the memory held before makes no difference."""
    times = [tuple(numbers(line)) for line in said(run("rest"), "check address catalogue")]
    assert len(times) == 10 and len(set(times)) == 1
    first, second = times[0]
    assert first > 20 and abs(first - second) <= 1


def test_statement_begins_in_the_last_months(run):
    lines = [numbers(line) for line in said(run("rest"), "check address statement")]
    assert len(lines) >= 8 and sum(count for count, _ in lines) > 20
    assert all(days <= 366 for _, days in lines)


def test_nobody_is_called_he(run):
    text = said(run("rest"), "check address released")[0]
    assert "They don't appear to have been released yet." in text


def test_hostile_company_says_who_helps(run):
    company, text = said(run("rest"), "check address tip")[0].split(";", 1)
    assert company in text and "work for their partners" in text and "work for them" not in text
