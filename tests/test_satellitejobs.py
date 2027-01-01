"""The six jobs with satellites: what is offered, how each one ends, and what never happens to them."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitejobs")]
CHECK = "check satellite job "
KINDS = ("listen", "picture", "fetch", "falsify", "lookaway", "burn")
RATING = {"listen": 5, "picture": 6, "fetch": 6, "falsify": 6, "lookaway": 7, "burn": 8}
DIFFICULTY = {"listen": 5, "picture": 6, "fetch": 6, "falsify": 7, "lookaway": 7, "burn": 9}


def steps(*names):
    return "".join(f"{CHECK}{name}\n" for name in names)


GAMES = {
    "offer": steps("first", "offer", "mix", "most", "tiers", "expire", "others", "extras", "mails"),
    "station": steps(*(f"end:{kind}:station" for kind in KINDS)),
    "dish": steps(*(f"end:{kind}:dish" for kind in KINDS)),
    "wrong": steps("wrong", "early", "missed", "noticed", "shifted", "late", "again"),
    "saved": steps("loaded:keep"),
    "gone": steps("gone", "route", "operator", "targets", "ship", "keep", "tidy"),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("satellitejobs")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in GAMES.items()}
    return lambda name: played[name.split()[0]].result()[int(name.endswith("home"))]


@pytest.mark.parametrize("kind", KINDS)
def test_offer(run, kind):
    """300 of each: rating, difficulty and payment of the design, at least 5 days, and six passes from one station."""
    (line,) = said(run("offer"), f"check satellite offer {kind}:")
    made, tier, rating, difficulty, least, most, middle, days, passes = numbers(line)
    assert made >= 290 and tier == 0
    assert rating == RATING[kind] and difficulty == DIFFICULTY[kind]
    assert least >= 69 and most <= 131 and 92 <= middle <= 108  # percent of base times difficulty
    assert days >= 5 and passes >= 6


def test_kinds_by_rating(run):
    """Nothing below Intermediate, then the kinds of this rating, and one in four times a step above."""
    shares = [numbers(line) for line in said(run("offer"), "check satellite mix rating")]
    below, intermediate, skilled, knowledgeable = shares
    assert below == [4, 0, 0, 0, 0, 0, 0]
    assert intermediate[0] == 5 and 65 <= intermediate[1] <= 85 and sum(intermediate[2:5]) >= 15 and intermediate[5:] == [0, 0]
    assert skilled[0] == 6 and all(skilled[1:5]) and 15 <= skilled[5] <= 35 and skilled[6] == 0
    assert knowledgeable[0] == 8 and all(knowledgeable[1:])


def test_never_more_than_three(run):
    assert said(run("offer"), "check satellite most") == ["3 offered, 3 reached"]


def test_other_kinds_keep_their_chances(run):
    """They do not count in any tier."""
    assert said(run("offer"), "check satellite tiers") == ["the same"]


def test_offers_go_after_a_week(run):
    assert said(run("offer"), "check satellite expire") == ["3 before, 0 after"]


def test_other_agents_never_take_them(run):
    """Neither the others nor the rival."""
    assert said(run("offer"), "check satellite others") == ["0 taken of 3, rival: none"]


def test_no_contract_race_surprise_or_trap(run):
    assert said(run("offer"), "check satellite extras") == ["60 jobs: 0 races, 0 surprises, 0 fake servers, 0 traps"]


def test_first_mails(run):
    """Uplink writes once at Intermediate, and each kind is explained once, in three sentences."""
    log = run("offer")
    assert said(log, "check satellite mail uplink") == ["0 before, 1 at Intermediate, 1 later"]
    lines = said(log, "check satellite mail kind")
    assert len(lines) == 6 and all(numbers(line)[1:] == [1, 1, 3] for line in lines)


def test_list_is_never_without_one(run):
    """An evening of play is only an hour or two of the game: the mail and the first job come at once, and the next soon."""
    assert said(run("offer"), "check satellite first") == ["before 0, at Intermediate 1, a mail, taken: 1 after 11 minutes, with three of their own 0"]


@pytest.mark.parametrize("way", ["station", "dish"])
@pytest.mark.parametrize("kind", KINDS)
def test_each_job_to_its_end(run, kind, way):
    """Taken, done by the programs, and paid."""
    assert said(run(way), f"check satellite end {kind} {way}:") == ["not before, done, paid, off the list"]


def test_wrong_file_is_refused(run):
    answers = said(run("wrong"), "check satellite wrong")
    assert answers == [
        "listen nothing: You don't appear to have attached the recording.",
        "listen other: This recording is from another satellite.",
        "listen old: This recording is older than our order.",
        "picture nothing: You don't appear to have attached the picture.",
        "picture other: This picture does not show the place.",
        "fetch nothing: You don't appear to have attached the file.",
        "falsify real: The real file is still there.",
        "falsify nothing: We cannot find our file there.",
    ]


def test_look_away_waits_for_its_pass(run):
    """Neither the message nor a turned camera is enough before it is over, and the pass is 2 to 4 days away."""
    answer, hours = said(run("wrong"), "check satellite early")[0].split(";")
    assert answer == "The pass is not over yet." and 48 <= int(hours) <= 97


def test_look_away_missed_twice(run):
    """The first time there is another pass, the second time it is over."""
    assert said(run("wrong"), "check satellite missed") == ["second pass, 1 mail, then failed"]


def test_look_away_noticed(run):
    """The operator has turned the camera back, before or in the middle of the pass."""
    assert said(run("wrong"), "check satellite noticed") == ["second pass, second pass, after the pass: paid"]


def test_look_away_with_another_orbit(run):
    assert said(run("wrong"), "check satellite shifted") == ["10 minutes: paid"]


def test_second_pass_before_the_due_date(run):
    assert said(run("wrong"), "check satellite late") == ["30 second passes, all before the due date"]


def test_there_is_always_a_second_pass(run):
    """Whatever satellite and place it is, also a ship, which has moved until then. Else the job would be paid for nothing."""
    assert said(run("wrong"), "check satellite again") == ["many, 0 without a second pass, 0 too late, 0 beside the place"]


def test_satellite_gone(run):
    """To listen there is another one. What is burned sees nothing, and somebody else has brought it down."""
    assert said(run("gone"), "check satellite gone") == [
        "listen: another satellite, 1 mail",
        "lookaway: paid",
        "burn: paid",
        "offered: gone from the list",
    ]


def test_saved_route_to_a_burned_satellite(run):
    """As with every server that is gone, the rest of the route is left."""
    assert said(run("gone"), "check satellite route") == ["ends at the station, still running"]


def test_operator_gone(run):
    """Without the server of the operator, the key is in the satellite."""
    assert said(run("gone"), "check satellite operator") == ["offered, key in the satellite, paid"]


def test_burn_targets(run):
    """Only listed ones, one at once, none that is needed, and always enough are left."""
    assert said(run("gone"), "check satellite targets") == [
        "200 draws: listed, never of the client, never needed by another",
        "2 at once: no",
        "3 relays left: no relay",
        "2 cameras left: no camera",
    ]


def test_ship_is_recognised_where_it_was(run):
    """It has moved on since the picture was taken."""
    assert said(run("gone"), "check satellite ship") == ["paid"]


def test_files_of_places_stay(run):
    """Other servers get new files after 40 days, these have their own."""
    before, after = numbers(said(run("gone"), "check satellite keep")[0])
    assert before == after >= 20


def test_old_files_of_jobs_go(run):
    """Every job to fetch or falsify leaves one, so the oldest go, but never one that is needed."""
    assert said(run("gone"), "check satellite tidy") == ["12 files, the one of the job too"]


def test_jobs_are_saved(run, tmp_path):
    (line,) = said(run("saved"), "check satellite loaded")
    explained, named = line.split(", ")
    assert explained == "same kinds explained"
    log, _ = play_steps(tmp_path, steps("kept"), before=run("saved home"))
    assert said(log, "check satellite kept") == [named]
