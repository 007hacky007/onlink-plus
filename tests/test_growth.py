"""The saved game stays small, however long somebody plays."""

import sqlite3
from concurrent.futures import ThreadPoolExecutor
from datetime import date

import pytest

from tests.jobs import numbers, play_steps, said, sizes
from tests.test_play import USERS

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("growth"),
]
MB = 1 << 20
# Mails that the player has not deleted. The local networks appear with the first visit, at most
# once for each of the 147 in the world
KEPT = ("message", "lan-system", "lan-link", "subnets")
LOADS = 10
VISITS = 16  # lines in the logs: about four other agents are at work at the same time


@pytest.fixture(scope="module")
def year(tmp_path_factory):
    """The homes of one busy agent after 0, 180 and 360 days, and of the one of day 180 who saved 50
    times ("again"), or came back LOADS times ("loaded")."""
    folder = tmp_path_factory.mktemp("growth")

    def busy(day, before):
        report, home = play_steps(folder, "check world busy 180\n", before, f"day{day}")
        line = next(line for line in report if line.startswith("check busy"))
        assert int(line.split()[4]) > 60 and int(line.split()[6]) > 15, line
        # With everything of 1.2: programs lie somewhere, and there is a rival
        assert int(line.split()[10]) >= 1 and not line.endswith("rival 0"), line
        # And of 1.3, where strikes of companies are one kind of affair: whatever it leaves behind belongs to something, or goes
        affairs, trails, doubles, alerts = numbers(said(report, "check hostile")[0])
        assert min(affairs, trails, doubles, alerts) >= 1  # Chance decides how many affairs there are, two to five
        # And of 1.4: keys, pictures, recordings and false files, and satellites that burn up
        assert numbers(said(report, "check sky")[-1])[0] >= 18
        return home

    def loaded(home):
        for i in range(LOADS):
            home = play_steps(folder, "check world save 1\n", home, f"load{i}")[1]
        return home

    homes = {0: play_steps(folder, "check world save 1\n", name="day0")[1]}
    homes[180] = busy(180, homes[0])
    with ThreadPoolExecutor(3) as pool:
        full = pool.submit(busy, 360, homes[180])
        again = pool.submit(play_steps, folder, "check world save 50\n", homes[180], "again")
        back = pool.submit(loaded, homes[180])
        homes.update({360: full.result(), "again": again.result()[1], "loaded": back.result()})
    return homes


def rows(home):
    return {table: count for table, (count, _) in sizes(home)[1].items()}


def test_a_busy_year_stays_small(year):
    size = {day: sizes(home)[0] for day, home in year.items()}
    assert size[360] <= 6 * MB and size[360] - size[180] <= MB / 2, size


def test_no_table_grows_for_ever(year):
    half, full = rows(year[180]), rows(year[360])
    # A table that keeps everything gains 550 and more. Logs: 600 to 1600 by chance, see the next test
    grown = {t: (half.get(t, 0), n) for t, n in full.items() if n > 200 and n > 1.25 * half.get(t, 0) + 200}
    assert not {t: n for t, n in grown.items() if t not in (*KEPT, "accesslog")}


@pytest.mark.parametrize("day", [180, 360])
def test_no_log_stays_longer_than_48_days(year, day):
    """40 days, and once a week they are looked through. Those of bank accounts have a rule of their own."""
    with sqlite3.connect(year[day] / USERS / "neo.db") as database:
        banks = {f"{number}(logbank)" for (number,) in database.execute("SELECT logbank FROM computer")}
        found = database.execute("SELECT date, sup_ref FROM accesslog WHERE date IS NOT NULL").fetchall()
    dates = [text.split("T")[0].split("-") for text, owner in found if owner in banks]
    days = [date(*map(int, parts)) for parts in dates]
    assert len(days) > 200 and (max(days) - min(days)).days <= 48


def test_removed_things_leave_no_rows(year):
    """Every row that names what it belongs to finds it in the save."""
    left = {}
    with sqlite3.connect(year[360] / USERS / "neo.db") as database:
        tables = [t for (t,) in database.execute("SELECT name FROM sqlite_master WHERE type = 'table'")]
        ids = {t: {i for (i,) in database.execute(f'SELECT id FROM "{t}"')} for t in tables if t != "sqlite_sequence"}
        for table in ids:
            columns = [c[1] for c in database.execute(f'PRAGMA table_info("{table}")')]
            if "sup_ref" not in columns:
                continue
            for owner, count in database.execute(f'SELECT sup_ref, count(*) FROM "{table}" GROUP BY sup_ref'):
                number, _, kind = str(owner or "").rstrip(")").partition("(")
                if kind in ids and int(number) not in ids[kind]:
                    left[table, kind] = left.get((table, kind), 0) + count
    assert not left


@pytest.mark.parametrize("home", ["again", "loaded"])
def test_saving_and_loading_adds_nothing(year, home):
    """What happens in the few minutes of the game is a job more, not one with every save. After
    loading, one computer in a hundred has a visitor and one in 500 a new file. They go like all others."""
    before, after = rows(year[180]), rows(year[home])
    allowed = {"accesslog": VISITS * LOADS, "data": 5 * LOADS} if home == "loaded" else {"accesslog": VISITS}
    assert not {
        t: (before.get(t, 0), n) for t, n in after.items() if n > before.get(t, 0) + allowed.get(t, LOADS / 2)
    }
    assert abs(sizes(year[home])[0] - sizes(year[180])[0]) <= sizes(year[180])[0] * 0.05


def test_files_of_a_short_company_have_whole_names(year):
    """BSC has three letters. The number of the file was lost, so nobody could copy them all."""
    with sqlite3.connect(year[360] / USERS / "neo.db") as database:
        assert not database.execute("SELECT title FROM data WHERE length(title) < 5").fetchall()
