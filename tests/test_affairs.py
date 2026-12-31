"""Whatever is hostile to the player asks one guard: one affair at a time, a warning first, quiet weeks after it."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said
from tests.test_play import play

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("affairs")]
CHECK = "check target affairs "
WAITS = ["race", "due", "tools"]
GAMES = {
    "careers": f"{CHECK}careers:0\n{CHECK}careers:1\n",
    "guard": (
        "".join(f"{CHECK}wait-{why}\n" for why in WAITS)
        + "".join(f"{CHECK}story-{phase}\n" for phase in ("none", "act4", "warned", "running", "bounty"))
        + f"{CHECK}jobs\n{CHECK}open\n{CHECK}speed\n{CHECK}bounty\n{CHECK}letters\n{CHECK}gone\n"
    ),
    "hostile": f"{CHECK}strikes\n{CHECK}enemy\n{CHECK}switch\n",
    "saved": f"{CHECK}prepare\n{CHECK}show\n",
    "dates": "check target dates now\n",
}
OPTIONS = (
    "wait userid_proceed\npause 2000\nclick options\npause 3000\nclick gameoptions\npause 2000\n"
    + "text generic_value 0\nclick generic_option 0\npause 700\n" * 3
    + "text generic_value 0\nclick generic_value 0\npause 700\nclick generic_option 0\npause 700\npicture options\n"
    "click generic_apply\npause 500\nclick generic_return\npause 3000\nclick gameoptions\npause 2000\ntext generic_value 0\nquit\n"
)


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("affairs")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


@pytest.fixture(scope="module")
def careers(run):
    """1000 careers of 200 days: without enemies, and with three hostile companies and an enemy rival."""
    lines = [line.split(";") for line in said(run("careers"), "check affairs careers")]
    return [dict(zip(("affairs", "overlap", "quiet", "mean", "twice", "wrong", "kinds"), line, strict=True)) for line in lines]


def test_never_two_affairs_in_1000_careers(careers):
    for career in careers:
        assert int(career["affairs"]) > 2000 and int(career["overlap"]) == 0


def test_quiet_time_is_at_least_12_days(careers):
    for career in careers:
        assert 12 <= int(career["quiet"]) <= 14


@pytest.mark.parametrize("enemies, least, most", [(0, 45, 62), (1, 26, 38)])
def test_how_often(careers, enemies, least, most):
    """Days from one warning to the next."""
    assert least <= float(careers[enemies]["mean"]) <= most


def test_never_the_same_kind_twice_in_a_row(careers):
    for career in careers:
        assert int(career["twice"]) == 0 and min(numbers(career["kinds"])[-3:]) > 0


def test_banks_government_and_stories_never_act(careers):
    for career in careers:
        assert int(career["wrong"]) == 0


@pytest.mark.parametrize("why", WAITS)
def test_attack_waits(run, why):
    """Ten days longer, and the day after the reason is gone it comes."""
    assert said(run("guard"), f"check affairs wait-{why}") == ["warned, then running"]


@pytest.mark.parametrize("why", ["none", "act4"])
def test_nothing_begins_while_a_story_runs(run, why):
    """A mission of a story, or the last part of the main one. 200 days with hostile companies."""
    begun, after = numbers(said(run("guard"), f"check affairs story-{why}")[0])
    assert begun == 0 and after > 0


@pytest.mark.parametrize("phase", ["warned", "running", "bounty"])
def test_story_calls_it_off(run, phase):
    """Balance, opinions, record, and the jobs with their dates are as before."""
    assert said(run("guard"), f"check affairs story-{phase}") == ["quiet, all as before, 0 lists, 0 races"]


def test_jobs_taken_during_an_affair_have_no_surprise_and_no_bet(run):
    during, without = said(run("guard"), "check affairs jobs")
    assert during == "60 without a surprise, 0 races"
    assert numbers(without)[0] < 60 and numbers(without)[1] > 0


def test_open_bet_is_over_when_an_affair_begins(run):
    assert said(run("guard"), "check affairs open") == ["never"]


def test_strikes_ask_the_guard(run):
    count, together, company, nearest = numbers(said(run("hostile"), "check affairs strikes")[0])
    assert count >= 2 and together == 0 and company >= 14 and nearest >= 12


def test_bounty_without_a_job_ends_after_20_days(run):
    assert said(run("guard"), "check affairs bounty") == ["19 days: running, 21 days: quiet, not forced any more"]


def test_company_says_what_it_will_do(run):
    for line in said(run("guard"), "check affairs letter"):
        phase, count, subject, text = line.split(";", 3)
        assert (phase, count, subject) == ("warned", "1", "We know who you are") and "omorrow" in text


def test_enemy_rival_asks_the_guard(run):
    deeds, outside, nearest = numbers(said(run("hostile"), "check affairs enemy")[0])
    assert deeds >= 4 and outside == 0 and nearest >= 20


def test_warning_sets_normal_speed(run):
    assert said(run("guard"), "check affairs speed") == ["3 then 1, paused stays 0"]


def test_switch_changes_how_often(run):
    lines = [line.split(";") for line in said(run("hostile"), "check affairs switch")]
    shortest = {name: int(least) for name, least, *_ in lines}
    kinds = {name: numbers(kinds) for name, _, _, kinds in lines}
    means = {name: float(mean) for name, _, mean, _ in lines}
    assert 12 <= shortest["normal"] <= 14 and 24 <= shortest["rare"] <= 27 and means["rare"] > 1.4 * means["normal"]
    assert sum(kinds["off"][4:]) == 0 < sum(kinds["off"]) and min(kinds["normal"][4:]) > 0


def test_three_clicks_lead_round(run, tmp_path):
    report, _ = play(tmp_path, "options", OPTIONS, run("saved", home=True))
    assert said(report, "text generic_value 0 =") == ["normal", "rare", "off", "normal", "off"]


def test_who_is_gone_ends_it(run):
    assert said(run("guard"), "check affairs gone") == ["warned: quiet", "running: quiet"]


def test_affair_survives_saving(run, tmp_path):
    before = said(run("saved"), "check affairs show")
    again = play_steps(tmp_path, f"{CHECK}show\n", run("saved", home=True), "affairs-again")[0]
    assert before and all(f"{key};" in before[0] for key in ("phase", "kind", "by", "due", "last", "alone"))
    assert re.search(r"phase;1\|kind;1\|", before[0]) and said(again, "check affairs show") == before


def test_dates_in_one_saved_line_stay_different(run):
    """When a backdoor is found and when it was made, the next day of a sniffer and its first, and the dates of an affair."""
    assert said(run("dates"), "check dates") == ["backdoor 2, sniffer 2, affair 3"]
