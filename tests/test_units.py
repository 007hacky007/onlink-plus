"""The units of the real world.  Only their names changed, no number did."""

import re
import sqlite3

import pytest

from tests.jobs import play_steps, said
from tests.test_play import TREE, USERS

SOURCE = TREE / "uplink/src"
OLD = re.compile(r"(?<![A-Za-z])(G[qQ](s|ds)?|Mq|[KM]Qds|G[hH]z(?<!GHz))(?![A-Za-z])|(?i:(giga|mega|kilo)-?\s?qu[a-z]*ds?)")
TEXT = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
ALLOWED = {"game/data/data.cpp": {" Gq / s )", " Gq )", " Ghz )", "Modem (1 Ghz)"}}  # to rename the parts of older agents

# Kind, price and number of every processor, modem, RAM and memory before the change, as both shops sold them
PARTS = [
    (1, 250, 20),  # CPU ( 20 Ghz )
    (1, 1000, 60),  # CPU ( 60 Ghz )
    (1, 1300, 80),  # CPU ( 80 Ghz )
    (1, 3000, 100),  # CPU ( 100 Ghz )
    (1, 5000, 120),  # CPU ( 120 Ghz )
    (1, 8000, 150),  # CPU ( 150 Ghz )
    (1, 12000, 200),  # CPU ( Turbo 200 Ghz )
    (1, 50000, 240),  # CPU ( Nano 240 Ghz )
    (1, 100000, 320),  # CPU ( Nano 320 Ghz )
    (1, 150000, 400),  # CPU ( Nano 400 Ghz )
    (1, 250000, 500),  # CPU ( Hyper 500 Ghz )
    (2, 1000, 1),  # Modem ( 1 Gq / s )
    (2, 2000, 2),  # Modem ( 2 Gq / s )
    (2, 4000, 4),  # Modem ( 4 Gq / s )
    (2, 6000, 6),  # Modem ( 6 Gq / s )
    (2, 8000, 8),  # Modem ( 8 Gq / s )
    (2, 10000, 10),  # Dual Channel Fibre Modem ( 10 Gq / s )
    (2, 12000, 12),  # Microwave Modem ( 12 Gq / s )
    (2, 16000, 16),  # Microwave Modem ( 16 Gq / s )
    (2, 20000, 20),  # Dual Channel Microwave Modem ( 20 Gq / s )
    (3, 300, 1),  # RAM ( 1 Gq )
    (3, 600, 2),  # RAM ( 2 Gq )
    (3, 1200, 4),  # RAM ( 4 Gq )
    (3, 1600, 6),  # RAM ( 6 Gq )
    (3, 2400, 8),  # RAM ( 8 Gq )
    (3, 4800, 16),  # RAM ( 16 Gq )
    (3, 7200, 24),  # RAM ( 24 Gq )
    (3, 9600, 32),  # RAM ( 32 Gq )
    (3, 19000, 64),  # RAM ( 64 Gq )
    (3, 25000, 96),  # RAM ( 96 Gq )
    (3, 35000, 128),  # RAM ( 128 Gq )
    (4, 3000, 8),  # Memory ( 1x8 Gq )
    (4, 5500, 16),  # Memory ( 2x8 Gq )
    (4, 8000, 24),  # Memory ( 3x8 Gq )
    (4, 11000, 32),  # Memory ( 4x8 Gq )
    (4, 15000, 48),  # Memory ( 6x8 Gq )
    (4, 20000, 64),  # Memory ( 8x8 Gq )
    (4, 27500, 96),  # Memory ( 12x8 Gq )
    (4, 35000, 128),  # Memory ( 16x8 Gq )
    (1, 60000, 288),  # CPU ( Async Nano 240 Ghz )
    (1, 120000, 384),  # CPU ( Async Nano 320 Ghz )
    (1, 175000, 475),  # CPU ( Async Nano 400 Ghz )
    (1, 300000, 600),  # CPU ( Async Hyper 500 GHz )
    (2, 16000, 16),  # qBit Modem ( 16 Gq / s )
    (2, 24000, 24),  # qBit Modem ( 24 Gq / s )
    (2, 32000, 32),  # qBit Modem ( 32 Gq / s )
    (2, 50000, 40),  # qBit Modem Z-12 ( 40 Gq / s )
]


def words(path):
    text = re.sub(r"/\*.*?\*/", "", path.read_text(encoding="latin-1"), flags=re.DOTALL)
    for line in text.splitlines():
        for found in TEXT.finditer(line):
            if not line[: found.start()].count("//"):
                yield found[1]


@pytest.mark.inputs
def test_no_old_unit_in_any_text():
    wrong = []
    for path in sorted([*SOURCE.rglob("*.cpp"), *SOURCE.rglob("*.h")]):
        name = path.relative_to(SOURCE).as_posix()
        wrong += [f"{name}: {text}" for text in words(path) if OLD.search(text) and text not in ALLOWED.get(name, ())]
    assert wrong == []


def test_no_old_unit_in_the_data():
    from modtools.inputs import public_root

    folder = public_root() / "port"
    wrong = [str(p) for p in folder.rglob("*") if p.suffix in {".txt", ".inc", ".cpp", ".html", ".md"} and OLD.search(p.read_text(encoding="latin-1"))]
    assert wrong == []


@pytest.mark.inputs
def test_numbers_stay():
    text = (SOURCE / "game/data/data.cpp").read_text(encoding="latin-1")
    rows = []
    for shop in ("HARDWARE_UPGRADES", "UPLINKLABS_HARDWARE_UPGRADES"):
        part = text[text.index(f"{shop} [] = {{"):].split("};")[0]
        rows += re.findall(r'^\s*"([^"]+)",\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),', part, re.MULTILINE)
    sold = [(int(kind), int(cost), int(data)) for name, kind, cost, _, data in dict.fromkeys(rows) if re.search(r"\d", name) and int(kind) <= 4]
    assert sold == PARTS


@pytest.mark.container
@pytest.mark.inputs
def test_old_parts_get_new_names(tmp_path):
    """And what is on its way is still fitted."""
    _, home = play_steps(tmp_path, "check address parts give\n")
    with sqlite3.connect(home / USERS / "neo.db") as database:
        tables = [t for (t,) in database.execute("SELECT name FROM sqlite_master WHERE type = 'table'")]
        events = [t for t in tables if "product" in [row[1] for row in database.execute(f'PRAGMA table_info("{t}")')]]
        assert len(events) == 1
        for table, column in (("hardware", "name"), ("gateway", "modemtype"), (events[0], "product")):
            for new, old in ((" Gbit/s )", " Gq / s )"), (" GB )", " Gq )"), (" GHz )", " Ghz )")):
                database.execute(f'UPDATE "{table}" SET {column} = replace({column}, ?, ?)', (new, old))
        assert database.execute("SELECT count(*) FROM hardware WHERE name LIKE '%Ghz%'").fetchone()[0] > 0
        assert "Gq / s" in " ".join(text for (text,) in database.execute("SELECT modemtype FROM gateway") if text)
    log, _ = play_steps(tmp_path, "check address parts show\ndate 3\npause 1000\ncheck address parts show\n", home, "again")
    have = "CPU ( 60 GHz ), RAM ( 96 GB ), Modem ( 6 Gbit/s )"
    first, then = said(log, "check address parts")
    assert first == f"{have}: 60 GHz, 96 GB, 6 Gbit/s, 128 GB"
    assert "CPU ( Turbo 200 GHz )" in then and ": 200 GHz, 96 GB, 6 Gbit/s, 128 GB" in then


@pytest.mark.inputs
def test_start_screen():
    text = (SOURCE / "game/scriptlibrary.cpp").read_text(encoding="latin-1")
    for words_ in ("2 GHz CPU", "512 kbit/s modem", "24 GB"):
        assert words_ in text
