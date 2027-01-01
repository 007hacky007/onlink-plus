"""Every kind of VDPIN lock has a program that opens it, and the shop sells it. For VSEC see test_improved.py."""

import pytest

from tests.jobs import play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("locks")]


def start(version):
    return f"""
check run VDPIN_Cracker {version}
pause 500
click vdpincrack_title *
"""


def opened(difficulty, version):
    return f"""
check lights {difficulty}
pause 500
check state
{start(version)}
wait vdpincrack_progress * = Finished*
check state
gone vdpincrack_title *
click VdpinScreen_proceed
pause 500
check state
"""


def refused(number, difficulty, version):
    """An empty bar is only found by the number of the window, which goes on with every program."""
    return f"""
check lights {difficulty}
pause 500
{start(version)}
wait vdpincrack_progress {number} = Error: Too complex
check state
click vdpincrack_close *
pause 500
"""


def states(report):
    return [line.removeprefix("lock is ") for line in said(report, "check") if line.startswith("lock is ")]


def test_vdpin_cracker_opens_every_kind_of_lights(tmp_path):
    report, _ = play_steps(tmp_path, opened(180, 1) + opened(250, 2) + opened(1000, 3))
    assert states(report) == ["closed", "open", "not there"] * 3


def test_vdpin_cracker_that_is_too_old_says_so(tmp_path):
    report, _ = play_steps(tmp_path, refused(1, 250, 1) + refused(2, 1000, 2))
    assert states(report) == ["closed"] * 2


def test_vdpin_cracker_stops_when_the_lock_is_gone(tmp_path):
    """Two at once: the first opens the lock, the player goes on, and the second has nothing to work on."""
    steps = f"""
check lights 180
pause 500
{start(1)}
wait vdpincrack_progress 1 = Cracking*
check run VDPIN_Cracker 1
click vdpincrack_title 2
wait vdpincrack_progress 1 = Finished*
click VdpinScreen_proceed
wait vdpincrack_progress 2 = Connection to VDPIN lost
check state
"""
    report, _ = play_steps(tmp_path, steps)
    assert states(report) == ["not there"]


def test_shop_of_a_new_world_sells_every_cracker(tmp_path):
    report, _ = play_steps(tmp_path, "check sale VDPIN_Cracker\ncheck sale VSEC_Cracker\ncheck sale SYS_VDPINView\n")
    assert said(report, "check sale") == ["VDPIN_Cracker 1 2 3", "VSEC_Cracker 1", "SYS_VDPINView 1"]
