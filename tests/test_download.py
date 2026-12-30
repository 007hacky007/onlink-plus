"""Downloads: checked, tried again, and safe when two programs want the same."""

import pytest

from modtools import download
from modtools.inputs import InputError, sha256_file


@pytest.fixture(autouse=True)
def at_once(monkeypatch):
    monkeypatch.setattr(download, "PAUSE", 0)


def test_the_next_address_is_asked_when_one_gives_something_else(tmp_path):
    (tmp_path / "wrong").write_bytes(b"Too many requests")
    (tmp_path / "right").write_bytes(b"the archive")
    addresses = [(tmp_path / name).as_uri() for name in ("missing", "wrong", "right")]
    download.fetch(addresses, sha256_file(tmp_path / "right"), tmp_path / "out")
    assert (tmp_path / "out").read_bytes() == b"the archive"


def test_nothing_is_left_when_no_address_has_it(tmp_path):
    (tmp_path / "wrong").write_bytes(b"something else")
    with pytest.raises(InputError, match="lib.tar.gz: not the expected version"):
        download.fetch([(tmp_path / "wrong").as_uri()], "0" * 64, tmp_path / "lib.tar.gz")
    assert not (tmp_path / "lib.tar.gz").exists()


def test_a_missing_address_is_named(tmp_path):
    with pytest.raises(InputError, match="could not be downloaded"):
        download.fetch([(tmp_path / "missing").as_uri()], "0" * 64, tmp_path / "out")


def test_the_second_of_two_programs_takes_what_the_first_made(tmp_path):
    for name in ("first", "second"):
        (tmp_path / name).mkdir()
        (tmp_path / name / "a.c").write_text("int a;\n")
        download.move(tmp_path / name, tmp_path / "target")
    assert [p.name for p in (tmp_path / "target").iterdir()] == ["a.c"]
