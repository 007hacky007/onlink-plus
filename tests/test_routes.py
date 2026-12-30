"""Route Limiter, Ping and Latency Masker: the longest route is not always the best one.

Checks that do not disturb each other share a game, and the games run side by side.
"""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, old_save, play_steps, said  # noqa: F401

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("routes")]

CONNECT = """
click worldmap_smallmap
wait worldmap_largemap
pause 500
text worldmap_delay
picture map{n}
click worldmap_connect
"""
SLOW = f"""
check new agent 5
check new route far
{CONNECT.format(n=1)}wait messagescreen_message = ROUTE TOO SLOW*
pause 3000
check new route told
check new route state
click messagescreen_click *
check run Latency_Masker 3
pause 300
{CONNECT.format(n=2)}wait messagescreen_maintitle = International News*
check new route state
click latencymasker_close *
pause 5000
check run Latency_Masker 3
pause 9000
check new route state
click latencymasker_close *
pause 7000
check new route state
wait disconnectedscreen_message = Connection terminated*
check new route state
"""
PING = f"""
check new agent 5
check new route near
{CONNECT.format(n=3)}wait messagescreen_maintitle = International News*
pause 12000
check new route state
click worldmap_connect
pause 1000
check new route near
check run Ping 1
pause 500
text ping_links *
text ping_total *
check new route links
click worldmap_smallmap
wait worldmap_largemap
pause 500
picture ping
click ping_close *
click worldmap_close
"""
GAMES = {
    "talk": "check new agent 6\ncheck new route talk\nclick contact_question 2 = How secure*\npause 5000\ncheck new route chat\npicture talk\n",
    "slow": SLOW,
    "ping": PING,
    "world": "check new agent 5\ncheck new route formula\ncheck new route where\ncheck new route place\ncheck new route open\n"
             "check run IP_Probe 1\nwait probe_go *\nclick probe_go *\nwait probe_display * = Results*\n"
             "check new route text\ncheck new route contracts\n",
}


@pytest.fixture(scope="module")
def games(tmp_path_factory):
    folder = tmp_path_factory.mktemp("routes")
    with ThreadPoolExecutor(4) as pool:
        yield {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}


def test_delay_is_that_of_the_design(games):
    routes, difference = numbers(said(games["world"].result()[0], "check formula")[0])
    assert routes == 500 and difference == 0


def test_slow_route_is_refused_without_a_trace(games):
    report = games["slow"].result()[0]
    delay = numbers(said(report, "check far")[0])[1]
    text = " ".join(said(report, "check told")[0].split())
    assert text.startswith(f"ROUTE TOO SLOW: {delay} ms. This system accepts 600 ms.")
    assert said(report, "check state")[0] == "connected no, logs 0, trace no, route kept yes"


def test_masker_has_to_keep_running(games):
    states = [line.split(",")[0] for line in said(games["slow"].result()[0], "check state")]
    # With it, after it was closed for five seconds, seven seconds after it was closed, and later
    assert states[1:] == ["connected yes", "connected yes", "connected yes", "connected no"]


def test_total_stands_beside_the_connect_button(games):
    report = games["slow"].result()[0]
    delay = numbers(said(report, "check far")[0])[1]
    shown = [line for line in report if line.startswith("text worldmap_delay")]
    assert f"{delay} / 600 ms" in shown[1] or f"{delay - 300} / 600 ms" in shown[1]  # known since it was refused
    assert f"{delay} ms" in shown[0]


def test_quick_route_stays(games):
    assert said(games["ping"].result()[0], "check state")[0].startswith("connected yes")


def test_ping_shows_every_link(games):
    report = games["ping"].result()[0]
    count, total = numbers(said(report, "check links")[0])
    delays = numbers(next(line for line in report if line.startswith("text ping_links")).split(" = ")[-1])
    assert len(delays) == count and sum(delays) == total
    assert numbers(next(line for line in report if line.startswith("text ping_total")).split(" = ")[-1])[0] == total


def limits(report, which=0):
    keys = ("news", "banks", "own", "limited", "mainframes", "guarded", "others")
    return dict(zip(keys, numbers(said(report, "check where")[which]), strict=True))


def test_where_limits_are(games, tmp_path):
    report, home = games["world"].result()
    found = limits(report)
    assert found["news"] == 600 and found["banks"] == 2 and found["own"] == found["guarded"] == found["others"] == 0
    assert 3 <= found["limited"] < found["mainframes"]
    found = limits(report, 1)
    assert found["news"] == 600 and found["banks"] == 2 and found["own"] == found["guarded"] == found["others"] == 0
    assert found["mainframes"] >= 6 and abs(found["limited"] / found["mainframes"] - 1 / 3) <= 0.1
    assert limits(play_steps(tmp_path, "check new route where\n", home, "again")[0]) == found


def test_old_world_has_the_news_database_only(tmp_path, old_save):  # noqa: F811
    found = limits(play_steps(tmp_path, "check new route where\n", old_save, "old")[0])
    assert found["news"] == 600 and found["banks"] == found["own"] == found["limited"] == found["guarded"] == found["others"] == 0


def test_contracts_and_stories_have_no_limit(games):
    assert said(games["world"].result()[0], "check contracts") == ["300, limited 0, stories limited 0"]


def test_client_names_the_limit_when_asked(games):
    assert "It accepts no route slower than 600 ms." in said(games["talk"].result()[0], "check chat")


def test_long_answers_are_not_cut_off(games):
    lines = said(games["talk"].result()[0], "check chat")
    assert lines and not any("|" in line for line in lines)
    text = " ".join(lines)
    assert "a Retina Scanner. You will need a Retina Printer. Expect a proxy, a firewall and a monitor. It accepts" in text


def test_limit_belongs_to_the_job_and_ip_probe_shows_it(games):
    assert said(games["world"].result()[0], "check text") == [
        "news 600 ms, shipping -, probe yes"]
