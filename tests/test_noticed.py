"""What it costs when somebody notices a hack: only later visits count, and only if their logs are still there."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("noticed")]


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("noticed")
    with ThreadPoolExecutor(2) as pool:
        played = {step: pool.submit(play_steps, folder, f"check address noticed {step}\n", name=step) for step in ("all", "save")}
    return lambda name, home=False: played[name].result()[home]


@pytest.mark.parametrize("what", ["sniffer", "page", "backdoor", "monitor"])
def test_only_later_visits_count(run, what):
    """In this order: the visit that installs it, one before, a later one, a later one whose logs were deleted."""
    assert said(run("all"), f"check address noticed {what}:") == ["nothing, nothing, harm, nothing"]


@pytest.mark.parametrize("what", ["news", "alert", "satellite"])
def test_deleted_logs_do_not_count(run, what):
    assert said(run("all"), f"check address noticed {what}:") == ["harm, nothing"]


def test_number_of_the_visit_is_saved(run, tmp_path):
    report, _ = play_steps(tmp_path, "check address noticed saved\n", before=run("save", home=True), name="again")
    assert [said(report, f"check address noticed {what}:") for what in ("sniffer", "page", "backdoor", "monitor")] == [["nothing"]] * 4
