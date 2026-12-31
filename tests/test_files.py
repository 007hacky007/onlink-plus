"""What stands in stolen files: real names, one text for each job, and now and then a hint."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said
from tests.test_play import texts

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("files"),
]
FILES = "check world files "


GAMES = {
    "texts": f"{FILES}texts\n{FILES}job\n",
    "hints": f"{FILES}chance\n{FILES}limit\n{FILES}logins\n",
    "viewer": (
        f"check give File_Viewer 1\n{FILES}give\n{FILES}copy\n"
        + f"{FILES}at:Plain\npause 1000\ntext fileviewer_file *\n{FILES}shown\npicture plain\n"
        + f"{FILES}at:Useful\npause 1000\n{FILES}shown\ntext fileviewer_copy *\npicture useful\n{FILES}notes\n"
        + f"click fileviewer_copy *\npause 1000\n{FILES}notes\ntext fileviewer_copy *\n"
        + f"{FILES}at:Locked\npause 1000\n{FILES}shown\ntext fileviewer_copy *\npicture locked\n"
        + f"{FILES}decrypt\npause 1000\n{FILES}shown\n"
        + f"{FILES}at:capture\npause 1000\n{FILES}shown\n"
        + f"{FILES}at:File_Viewer\npause 1000\ntext fileviewer_file *\n"
    ),
    # With the mouse, as a player does it. The window hangs on the mouse, and there is no room for it at the right
    "mouse": (
        f"check give File_Viewer 1\n{FILES}give\nclick hud_memory\nwait memory_title\npause 1500\ncheck run File_Viewer 1\npause 500\n"
        + f"click memory_block 0\nwait fileviewer_file * = This is not a data file\n{FILES}beside\npicture beside\n"
        + f"{FILES}at:Plain\npause 500\ntext fileviewer_file *\n"
        + "click fileviewer_title *\npause 500\nclick memory_block 0\nwait fileviewer_file * = This is not a data file\npause 100\n"
    ),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("files")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def shown(report):
    return said(report, "check files shown")


def gave(run):
    """Company, boss, administrator, and what the hint is about."""
    return said(run("viewer"), "check files gave")[0].split(";")


def test_viewer_leaves_the_file_under_the_mouse_free(run):
    report = run("mouse")
    assert [line for line in report if line.startswith("text fileviewer_file")] == ["text fileviewer_file * = Plain-data-1"]
    assert said(report, "check files beside") == ["yes"]  # the names are at the left of the list
    assert "pause 100" in report


def test_48_texts_with_real_names(run):
    found = said(run("texts"), "check files text")
    company, boss, admin = said(run("texts"), "check files names")[0].split(";")
    assert len(found) == len(set(found)) == 48
    assert not [text for text in found if "{" in text or "}" in text]
    assert all(len(text.split("|")) <= 12 and max(map(len, text.split("|"))) <= 52 for text in found)
    assert sum(name in " ".join(found).replace("|", " ") for name in (company, boss, admin)) == 3
    assert sum(boss in text or admin in text for text in found) >= 24


def test_file_of_a_job_fits_the_job(run):
    jobs = [line.split(";", 2) for line in said(run("texts"), "check files job")]
    assert len(jobs) >= 15
    for employer, _, text in jobs:
        assert employer in text.replace("|", " "), text
    # A new text each time: twenty for research and programs, twenty for all others
    bodies = [(kind, text.replace("|", " ").replace(employer, "").split("  ", 1)[1]) for employer, kind, text in jobs]
    for kind in ("research", "data"):
        some = [body for k, body in bodies if k == kind]
        assert len(some) == len(set(some))


def test_one_file_in_eight_has_a_hint(run):
    hints, _, possible = numbers(said(run("hints"), "check files chance")[0])[:3]
    assert 0.09 <= hints / 800 <= 0.16
    assert possible >= 700


def test_company_gives_one_hint_in_30_days(run):
    assert [numbers(line)[1] for line in said(run("hints"), "check files limit day")] == [1, 0, 1]


def test_login_is_no_administrator_and_no_customer(run):
    assert said(run("hints"), "check files logins") == ["50, 0 wrong"]


def test_file_is_read_in_a_window(run):
    plain = shown(run("viewer"))[0]
    assert texts(run("viewer"), "fileviewer_file *")[0] == "Plain-data-1"
    assert len(plain) > 40 and "{" not in plain


def test_hint_goes_into_the_notepad(run):
    *_, hint = gave(run)
    ip, name, code = re.fullmatch(r".*\|([\d.]+)\|Name: (.*)\|Code: (.*)", hint).groups()
    useful = shown(run("viewer"))[1]
    assert all(part in useful for part in (ip, name, code))
    before, after = said(run("viewer"), "check files notes")
    assert numbers(after)[0] == numbers(before)[0] + 1 and after.endswith(hint)
    assert texts(run("viewer"), "fileviewer_copy *")[:2] == ["Copy to notes", ""]


def test_encrypted_file_shows_signs(run):
    company, boss, admin, _ = gave(run)
    useful, locked, decrypted = shown(run("viewer"))[1:4]
    assert not [name for name in (company, boss, admin) if name in locked]
    assert " " not in locked.replace("|", "") and len(locked) > 40
    assert decrypted == useful
    assert texts(run("viewer"), "fileviewer_copy *")[2] == ""


def test_captured_traffic_stays_what_it_is(run):
    assert said(run("viewer"), "check files captured") == ["1.2.3.4;-1;20260101000000"]
    assert "no text" in shown(run("viewer"))[4]


def test_program_is_no_data_file(run):
    assert texts(run("viewer"), "fileviewer_file *")[-1] == "This is not a data file"


def test_same_copy_reads_the_same_after_loading(run, tmp_path):
    steps = f"{FILES}at:Useful\npause 1000\n{FILES}shown\n{FILES}at:Copied\npause 1000\n{FILES}shown\n"
    again = play_steps(tmp_path, steps, run("viewer", home=True), "files-again")[0]
    assert shown(again)[0] == shown(run("viewer"))[1] and len(shown(again)[1]) > 40


def test_file_copier_marks_the_file_and_its_copy(run):
    assert said(run("viewer"), "check files copied") == ["marked, same yes"]
