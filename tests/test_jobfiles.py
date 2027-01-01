"""Files that are handed over or asked for talk about what the page of their job says."""

import ast
import re
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor

import pytest

from modtools.inputs import workspace
from tests.jobs import play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("jobfiles")]
SOURCE = workspace() / "private/uplink/uplink/src/world/generator"
KINDS = ("plant", "steal", "stealall", "destroy", "destroyall", "offer", "news", "harvest", "trap", "satellite")
STORIES = {
    "document": ("Plant a document on a rival's file server", "FALSEDOCUMENTS"),
    "research": ("Upload falsified research to a rival system", "FALSERESULTS"),
    "drop": ("Leave a file on a remote system", "DEADDROPS"),
}
GAMES = {
    "jobs": "".join(f"check address file {kind}\n" for kind in KINDS if kind != "satellite"),
    "satellites": "check address file satellite\n",
}


def table(name, file="filetexts.cpp"):
    """The texts of a table in the source, as patterns with anything in the place of a name or a number."""
    code = (SOURCE / file).read_text(encoding="latin-1").replace("\r\n", "\n")
    start = re.search(rf"\b{name} (?:\[\w*\] ?)+ = \{{", code)
    assert start, f"no table {name}"
    rows = code[start.end() : code.index("\n};", start.end())]
    literals = re.findall(r'(?:"(?:[^"\\]|\\.)*"\s*)+', rows)
    texts = [ast.literal_eval("(" + literal + ")").replace("\n", " ") for literal in literals]
    return [re.compile(re.sub(r"\\\{\w\\\}", ".+?", re.escape(text))) for text in texts]


@pytest.fixture(scope="module")
def files(tmp_path_factory):
    folder = tmp_path_factory.mktemp("jobfiles")
    with ThreadPoolExecutor(2) as pool:
        reports = list(pool.map(lambda name: play_steps(folder, GAMES[name], name=name)[0], GAMES))
    found = defaultdict(list)
    for report in reports:
        for line in said(report, "check address file"):
            kind, page, employer, subject, title, mail, text = line.split("~", 6)
            found[kind].append({"page": page, "employer": employer, "subject": subject, "title": title,
                                "mail": mail.replace("|", " "), "text": text.replace("|", " ")})
        for line in said(report, "check address place"):
            kind, title, text = line.split("~", 2)
            found["place"].append({"kind": int(kind), "title": title, "text": text.replace("|", " ")})
    return found


def planted(files, story):
    some = [file for file in files["plant"] if file["page"] == STORIES[story][0]]
    assert len(some) == 8
    return some


@pytest.mark.parametrize("story", STORIES)
def test_planted_file_talks_about_its_job(files, story):
    texts = [file["text"] for file in planted(files, story)]
    patterns = table(STORIES[story][1])
    assert len(patterns) == 8
    which = [[i for i, pattern in enumerate(patterns) if pattern.search(text)] for text in texts]
    assert sorted(which) == [[i] for i in range(8)]  # none returns within eight jobs
    ordinary = [pattern for name in ("MEMOS", "MAILS", "LISTS", "ACCOUNTS") for pattern in table(name)]
    assert not [text for text in texts if any(pattern.search(text) for pattern in ordinary)]
    assert not [text for text in texts if "{" in text]


def test_falsified_research_does_not_name_its_author(files):
    assert not [f for f in planted(files, "research") if f["employer"] in f["text"]]


def test_document_names_the_target(files):
    assert all(f["subject"] in f["text"] for f in planted(files, "document"))


def test_mail_says_what_is_in_the_file(files):
    words = {"document": "a memo", "research": "the results", "drop": "whoever collects it"}
    for story, word in words.items():
        for file in planted(files, story):
            assert word in file["mail"]
            assert not [other for other in words.values() if other != word and other in file["mail"]]


@pytest.mark.parametrize("kind", ["steal", "destroy", "offer", "trap"])
def test_file_of_a_rival_is_worth_it(files, kind):
    """The text says why the client wants it, and is about research only when the page says so."""
    jobs = table("JOBS")
    assert files[kind]
    for file in files[kind]:
        assert file["employer"] in file["text"], file
        which = next(i for i, pattern in enumerate(jobs) if pattern.search(file["text"])) // 10
        assert which in ((0, 3) if "research" in file["page"] else (1, 2)), file


@pytest.mark.parametrize("kind", ["stealall", "destroyall"])
def test_all_files_of_a_server_are_what_the_page_says(files, kind):
    jobs, records = table("JOBS"), table("RECORDS")
    hints = [pattern for name in ("LOGINS", "RIVALS", "PROTOTYPES") for pattern in table(name)]
    names = ("-rsrch ", "-corp ", "-custmr ", "-softw ")
    subjects = {"research": 0, "corporate": 1, "customer": 2, "software": 3, "source code": 3}
    seen = set()
    for file in files[kind]:
        wanted = next(number for word, number in subjects.items() if word in file["page"])
        if names[wanted] not in file["title"]:
            continue  # of another job on the same server
        about = [i // 10 for i, p in enumerate(jobs) if p.search(file["text"])] + [i // 6 for i, p in enumerate(records) if p.search(file["text"])]
        assert about == [wanted] or any(p.search(file["text"]) for p in hints), file
        seen.add(wanted)
    assert len(seen) >= 3


def test_story_for_the_news_can_be_read(files):
    assert len(files["news"]) >= 5
    for file in files["news"]:
        assert file["subject"] in file["text"], file


def test_captured_traffic_says_whose_it_is(files):
    assert len(files["harvest"]) == 5
    assert all(file["subject"] in file["text"] for file in files["harvest"])


def test_recording_names_its_satellite(files):
    assert files["listen"] and all(file["subject"] in file["text"] for file in files["listen"])


def test_files_of_a_place_talk_about_it(files):
    """A pressure log is about pressure, a contract about a contract."""
    words = {
        "drilling-log": "drill", "pressure": "pressure", "measurement": "measure", "crew-list": "crew",
        "ice-core": "core", "weather": "wind", "expedition": "expedition", "mail-archive": "letter",
        "freight-paper": "container", "course": "course", "engine-log": "engine", "harbour": "harbour",
        "deposit": "deposit", "ledger": "ledger", "minutes": "minutes", "contract": "contract",
    }
    for file in files["fetch"] + files["real"] + files["place"]:
        word = words[file["title"].rsplit("-", 1)[0]]
        assert word in file["text"].lower(), file
    assert len({file["title"].rsplit("-", 1)[0] for file in files["place"]}) >= 14
    assert len({file["text"] for file in files["place"]}) >= 30


def test_false_measurements_are_measurements(files):
    assert len(files["false"]) >= 5
    for real, false in zip(files["real"], files["false"]):
        assert real["title"] == false["title"] and real["text"] != false["text"]
        name = real["title"].rsplit("-", 1)[0]
        assert name not in ("crew-list", "expedition", "mail-archive", "harbour", "minutes")
        if false["page"] == "Falsify the measurements of a remote station":
            assert name in ("drilling-log", "pressure", "measurement", "ice-core", "weather")
        assert "numbers" in false["mail"]
