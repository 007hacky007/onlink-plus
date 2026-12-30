import hashlib
import os
import re
import shutil
import struct
import subprocess
from pathlib import Path

import pytest

from modtools import run
from modtools.build import run_in_container
from modtools.inputs import InputError, workspace
from modtools.link import link_tree
from modtools.run import container_command, run_program

DATA = "inputs/onlink/data.dat"


@pytest.fixture
def no_container(monkeypatch):
    """A refusal has to come before anything is started."""

    def started(*args, **kwargs):
        raise AssertionError("a container was started")

    monkeypatch.setattr(subprocess, "run", started)


@pytest.fixture
def program(tmp_path):
    (tmp_path / "program").write_bytes(b"\x7fELF an invented program")
    return tmp_path / "program"


@pytest.mark.inputs
@pytest.mark.parametrize("copied", [False, True])
def test_original_binary_is_refused(tmp_path, no_container, copied):
    original = workspace() / "inputs/onlink/onlink"
    if copied:
        original = shutil.copyfile(original, tmp_path / "another-name")
    try:
        with pytest.raises(InputError, match="original program"):
            run_program(workspace(), original, tmp_path / "out", tmp_path / "home")
    finally:
        (tmp_path / "another-name").unlink(missing_ok=True)
    assert not (tmp_path / "home").exists() and not (tmp_path / "out").exists()


def headers(data):
    """Position, type, flags, start and size of every program header."""
    first, size, count = (*struct.unpack_from("<Q", data, 32), *struct.unpack_from("<HH", data, 54))
    for at in range(first, first + size * count, size):
        kind, flags, start, _, _, length = struct.unpack_from("<IIQQQQ", data, at)
        yield kind, flags, start, length


def stripped(data):
    end = max(start + length for kind, _, start, length in headers(data) if kind == 1)
    data[40:48] = bytes(8)  # where the sections are
    data[60:64] = bytes(4)  # how many there are, and the one with their names
    return data[:end]


def one_byte_changed(data):
    start = next(start for kind, flags, start, _ in headers(data) if kind == 1 and flags & 1)
    data[start + 0x1000] ^= 0xFF
    return data


@pytest.mark.inputs
@pytest.mark.parametrize("change", [stripped, one_byte_changed])
def test_altered_original_is_refused(tmp_path, no_container, change):
    data = change(bytearray((workspace() / "inputs/onlink/onlink").read_bytes()))
    copy = tmp_path / "copy"
    copy.write_bytes(data)
    try:
        with pytest.raises(InputError, match="original program"):
            run_program(workspace(), copy, tmp_path / "out", tmp_path / "home")
    finally:
        copy.unlink()
    assert not (tmp_path / "home").exists() and not (tmp_path / "out").exists()


@pytest.mark.inputs
def test_our_build_is_not_taken_for_the_original(tmp_path, monkeypatch):
    built = tmp_path / "game"
    link_tree(workspace(), workspace() / "private/uplink", built)
    monkeypatch.setattr(
        subprocess, "run", lambda command, **_: subprocess.CompletedProcess(command, 0, "", "")
    )
    run_program(workspace(), built, tmp_path / "out", tmp_path / "home")
    written = (tmp_path / "out/program.sha256").read_text()
    assert written == hashlib.sha256(built.read_bytes()).hexdigest() + "\n"


@pytest.mark.inputs
@pytest.mark.parametrize("name", ["out", "home"])
def test_file_as_directory_is_refused(tmp_path, program, no_container, name):
    (tmp_path / name).write_text("mine")
    with pytest.raises(InputError, match=f"{name}: not a directory"):
        run_program(workspace(), program, tmp_path / "out", tmp_path / "home")
    assert (tmp_path / name).read_text() == "mine"


@pytest.mark.inputs
@pytest.mark.parametrize("out, home", [("runs", "runs/home"), ("runs/out", "runs")])
def test_directories_inside_each_other_are_refused(tmp_path, program, no_container, out, home):
    with pytest.raises(InputError, match="inside"):
        run_program(workspace(), program, tmp_path / out, tmp_path / home)
    assert not (tmp_path / "runs").exists()


@pytest.mark.parametrize("data", [None, b"something else"])
def test_other_data_is_refused(tmp_path, program, no_container, data):
    if data:
        (tmp_path / DATA).parent.mkdir(parents=True)
        (tmp_path / DATA).write_bytes(data)
    with pytest.raises(InputError, match="data.dat"):
        run_program(tmp_path, program, tmp_path / "out", tmp_path / "home")
    assert not (tmp_path / "home").exists() and not (tmp_path / "out").exists()


@pytest.mark.inputs
def test_foreign_home_is_refused(tmp_path, program, no_container):
    (tmp_path / "home/.uplink-reconnected/users").mkdir(parents=True)
    with pytest.raises(InputError, match="home"):
        run_program(workspace(), program, tmp_path / "out", tmp_path / "home")
    assert [p.name for p in (tmp_path / "home").iterdir()] == [".uplink-reconnected"]


@pytest.mark.inputs
def test_old_results_are_not_mixed_with_new_ones(tmp_path, program, no_container):
    (tmp_path / "out").mkdir()
    (tmp_path / "out/picture-010.png").write_bytes(b"old")
    with pytest.raises(InputError, match="out.*not empty"):
        run_program(workspace(), program, tmp_path / "out", tmp_path / "home")


@pytest.mark.inputs
def test_home_of_an_earlier_run_is_accepted(tmp_path, program, monkeypatch):
    started = []
    done = subprocess.CompletedProcess([], 0, "", "")
    monkeypatch.setattr(subprocess, "run", lambda *a, **k: started.append(a[0]) or done)
    for out in ("first", "second"):
        run_program(workspace(), program, tmp_path / out, tmp_path / "home")
        (tmp_path / "home/.uplink-reconnected").mkdir(exist_ok=True)
    assert len(started) == 2


def test_container_options(tmp_path):
    names = ("program", "data.dat", "out", "home")
    command = container_command(*(tmp_path / name for name in names), 60)
    text = " ".join(command)
    for option in (
        "--network none",
        "--read-only",
        "--cap-drop ALL",
        "--security-opt no-new-privileges",
        "--user 1000:1000",
        "--pids-limit 128",
        "--memory 2g",
        "--tmpfs /tmp",
        "--pull never",
        "-e HOME=/home/player",
        "-e SDL_AUDIODRIVER=dummy",
        "-e LIBGL_ALWAYS_SOFTWARE=1",
    ):
        assert f" {option} " in text
    mounts = [command[n + 1] for n, word in enumerate(command) if word == "-v"]
    assert mounts == [
        f"{tmp_path}/program:/game/onlink:ro",
        f"{tmp_path}/data.dat:/game/data.dat:ro",
        f"{tmp_path}/out:/out",
        f"{tmp_path}/home:/home/player",
    ]
    assert not {"--mount", "--volume", "--privileged", "--device", "--publish", "-p"} & {*command}


def build(tmp_path, *flags):
    (tmp_path / "source").mkdir()
    (tmp_path / "built").mkdir()
    shutil.copy(Path(__file__).parent / "fixtures/rectangle.c", tmp_path / "source")
    command = ["gcc-7", *flags, "rectangle.c", "-o", "/out/program", "-lSDL", "-lGL"]
    run_in_container(tmp_path / "source", command, writable=tmp_path / "built")
    return tmp_path / "built/program"


REACHED = """arguments: 1 --windowed
user: 1000
data: yes
write /game/new: no
write /usr/new: no
network: no
"""


@pytest.mark.container
@pytest.mark.inputs
def test_time_limit_keeps_log_and_picture(tmp_path):
    built = build(tmp_path)
    for attempt in range(6):
        out = tmp_path / f"out{attempt}"
        result = run_program(workspace(), built, out, tmp_path / "home", seconds=14)
        # Now and then SDL 1.2 cannot open the new screen. The cause is not known.
        if not result.log.endswith("SDL: Couldn't open X11 display\n"):
            break
    assert result.exit_code is None
    assert REACHED in result.log and "renderer: " in result.log
    assert [p.name for p in result.pictures] == ["picture-010.png", "picture-end.png"]
    for picture in result.pictures:
        command = ["docker", "run", "--rm", "--network", "none", "--platform", "linux/amd64"]
        command += ["-v", f"{picture}:/picture.png:ro", "--entrypoint", "convert", run.IMAGE]
        command += ["/picture.png", "-format", "%c", "histogram:info:"]
        text = subprocess.run(command, check=True, capture_output=True, text=True).stdout
        colours = {name: int(count) for count, name in re.findall(r"(\d+): .*#(\w{6})", text)}
        rectangle = 320 * 240
        assert colours == {"C81E5A": rectangle, "000000": 1280 * 1024 - rectangle}


@pytest.mark.container
@pytest.mark.inputs
def test_crash_is_reported_with_its_log(tmp_path):
    built = build(tmp_path, "-DCRASH")
    result = run_program(workspace(), built, tmp_path / "out", tmp_path / "home")
    assert result.exit_code == 134
    assert REACHED in result.log
    assert "about to stop\n" in result.log and "last words\n" in result.log
    assert (tmp_path / "out/log").read_text().endswith("about to stop\n")


@pytest.mark.inputs
def test_container_that_does_not_end_is_stopped(tmp_path, program, monkeypatch):
    commands = []

    def started(command, **kwargs):
        commands.append(command)
        if command[1] == "run":
            (tmp_path / "home/.uplink-reconnected").mkdir()
            (tmp_path / "home/.uplink-reconnected/log").write_text("so far\n")
            raise subprocess.TimeoutExpired(command, kwargs["timeout"])

    monkeypatch.setattr(subprocess, "run", started)
    result = run_program(workspace(), program, tmp_path / "out", tmp_path / "home", seconds=5)
    assert (result.exit_code, result.log, result.pictures) == (None, "so far\n", [])
    name = commands[0][commands[0].index("--name") + 1]
    assert commands[1] == ["docker", "kill", name]


@pytest.mark.inputs
@pytest.mark.parametrize("hangs", [False, True])
def test_links_left_by_the_program_are_not_followed(tmp_path, program, monkeypatch, hangs):
    """The program writes both directories, so nothing in them may lead out of them."""
    secret = tmp_path / "secret"
    secret.mkdir()
    for name in ("log", "exit-code"):
        (secret / name).write_text("77")

    def started(command, **kwargs):
        if command[1] == "run":
            (tmp_path / "home/.uplink-reconnected").symlink_to(secret)
            for name in ("log", "exit-code"):
                (tmp_path / "out" / name).symlink_to(secret / name)
            (tmp_path / "out/picture-end.png").symlink_to(secret / "log")
            os.mkfifo(tmp_path / "out/output")
            if hangs:
                raise subprocess.TimeoutExpired(command, kwargs["timeout"])
        return subprocess.CompletedProcess(command, 0, "", "")

    monkeypatch.setattr(subprocess, "run", started)
    result = run_program(workspace(), program, tmp_path / "out", tmp_path / "home")
    assert (result.exit_code, result.log, result.pictures) == (None, "", [])
    assert [(secret / name).read_text() for name in ("log", "exit-code")] == ["77", "77"]


@pytest.mark.inputs
def test_marker_that_is_a_link_is_refused(tmp_path, program, no_container):
    (tmp_path / "home").mkdir()
    (tmp_path / "elsewhere").write_text("")
    (tmp_path / "home" / run.MARKER).symlink_to(tmp_path / "elsewhere")
    with pytest.raises(InputError, match="home"):
        run_program(workspace(), program, tmp_path / "out", tmp_path / "home")
