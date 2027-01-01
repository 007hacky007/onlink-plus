"""The faces of the people in the databases."""

import pytest
from PIL import Image

from modtools import moddata
from modtools.inputs import public_root
from tests.jobs import numbers, play_steps, said

RECORDS = public_root() / "port/data/graphics/records"


STORY = [1000, 1001, 1003, 1005]


def test_pictures_have_the_format_of_the_old_ones():
    for number in [*range(21, 51), *range(101, 133), *range(201, 229), *STORY]:
        path = RECORDS / f"photo{number}.png"
        with Image.open(path) as picture:
            assert picture.size == (128, 160) and picture.mode == "L", path.name
        assert path.stat().st_size < 40_000, path.name


def test_first_twenty_men_are_those_of_uplink():
    rows = {name: rest for name, *rest in moddata.rows(public_root() / "port/data")}
    for number in range(1, 21):
        assert rows[f"graphics/records/photo{number}.png"][:2] == ["uplink", f"graphics/photos/image{number}.tif"]


@pytest.mark.container
@pytest.mark.inputs
@pytest.mark.xdist_group("photos")
def test_no_face_twice_before_all_were_used(tmp_path):
    report, _ = play_steps(tmp_path, "check new faces\n")
    men, all_men, women, all_women, most, none, wrong = numbers(said(report, "check faces")[0])
    assert (men, all_men, women, all_women) == (57, 57, 53, 53)
    assert most <= 3 and wrong == 0
    assert none == 3  # the story shows no picture of Vasilis, Michael Brown and Clair Patterson
