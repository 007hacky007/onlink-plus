"""What a player does that nobody has thought of: cutting the line at the last moment, no free RAM, options changed during an attack."""

import re

import pytest

from tests.jobs import play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("details")]
STEPS = ("third", "ram", "speed", "off", "full", "keys", "proofs", "price", "clients", "tools", "twice", "nobody")


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("details")
    report = play_steps(folder, "".join(f"check target details {step}\n" for step in STEPS), name="details")[0]
    return lambda step: said(report, f"check details {step}")


def test_cut_in_the_third_step_saves_everything(run):
    """They are still taking something. So quitting there costs nothing either."""
    assert run("third") == ["file in step 3, opinion 0, nothing taken", "program in step 3, opinion 0, nothing taken"]


def test_parts_of_the_panel_use_no_ram_when_they_are_clicked(run):
    assert run("ram") == ["without the panel 0 lost, a box", "with the panel 0 lost, no box"]


def test_game_slows_down_when_a_time_limit_begins(run):
    assert run("speed") == ["entry normal", "log normal"]


def test_switching_attacks_off_ends_the_one_that_runs(run):
    """Break-in on its way, false entry, trap in the list. A blacklist is not an attack of this kind."""
    assert run("off") == [
        "warned, then quiet, record clean, no trap",
        "running, then quiet, record clean, no trap",
        "running, then quiet, record clean, no trap",
        "warned, then warned, record clean, no trap",
    ]


def test_full_ram_does_not_block_the_screen(run):
    """The trace works all the same, only its window is missing."""
    assert run("full") == ["0 boxes, alarm, traced"]


def test_alarm_does_not_take_the_key_that_is_being_chosen(run):
    assert run("keys") == ["still choosing, alarm waits, then open"]


def test_older_proof_can_be_used_after_the_newer_one(run):
    assert run("proofs") == ["1 news, Published"]


def test_proof_sells_for_what_the_mail_says(run):
    assert run("price") == ["an offer, paid"] * 2


def test_clients_read_the_false_entry(run):
    """And taking it back leaves the other lines as they were."""
    assert run("clients") == ["1 with the entry, 0 without, 2 of others"]


def test_missing_tool_does_not_stop_everything_for_ever(run):
    line = run("tools")[0]
    assert re.match("quiet after", line) and 12 <= int(line.split()[2]) <= 18


def test_fake_server_catches_only_once(run):
    assert run("twice") == ["opinion -10, 2 letters, not connected"]


def test_order_of_a_company_that_is_gone(run):
    assert run("nobody") == ["Nobody is left"]
