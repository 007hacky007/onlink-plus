"""Where a port keeps its files, and what its game does before it opens a window."""

import shutil
import subprocess

import pytest

from modtools.inputs import public_root, workspace
from tests.test_owned import installed

PORT = public_root() / "port"
pytestmark = [
    pytest.mark.inputs,
    pytest.mark.skipif(shutil.which("c++") is None, reason="no C++ compiler"),
]


@pytest.fixture(scope="module")
def programs(tmp_path_factory):
    folder = tmp_path_factory.mktemp("places")
    common = [PORT / "owned/owned.cpp"]
    common += [PORT / f"common/{name}.cpp" for name in ("places", "zip", "picture", "files")]
    checks = ["-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined"]
    includes = [f"-I{PORT / name}" for name in ("owned", "common")]
    includes.append(f"-I{workspace() / 'inputs/uplink155/contrib/unrar'}")  # unrar.h
    files = [PORT / "common/start_test.cpp", PORT / "game/start.cpp", *common]
    command = ["c++", "-std=c++17", "-g", *checks, *includes, *files]
    subprocess.run([*command, "-o", folder / "start"], check=True)
    return folder


def data_folder(home):
    mac = home / "Library/Application Support/Uplink Reconnected"
    return mac if (home / "Library").exists() else home / ".uplink-reconnected"


@pytest.fixture
def home(tmp_path):
    folder = tmp_path / "home of ž"
    folder.mkdir()
    if subprocess.run(["uname"], capture_output=True, text=True).stdout.strip() == "Darwin":
        (folder / "Library").mkdir()
    return folder


def start(programs, home, *arguments):
    return subprocess.run(
        [programs / "start", *arguments], capture_output=True, text=True, env={"HOME": str(home)}
    )


def test_game_does_not_start_without_uplink(programs, home):
    done = start(programs, home)
    assert done.returncode == 3
    assert "Uplink: Reconnected is a mod and needs Uplink by Introversion Software" in done.stderr


def test_game_does_not_start_without_its_own_file(programs, home, tmp_path):
    remember(home, installed(tmp_path / "Uplink"))
    done = start(programs, home)
    assert done.returncode == 4 and "reconnected.dat" in done.stderr


def test_game_starts_with_both(programs, home, tmp_path):
    remember(home, installed(tmp_path / "Uplink"))
    package = programs / "reconnected.dat"
    package.write_text("only its presence counts here")
    try:
        done = start(programs, home)
        assert done.returncode == 0, done.stderr
        assert done.stdout.splitlines() == [f"{programs}/reconnected", f"{data_folder(home)}/"]
        assert start(programs, home, "/mine/").stdout.splitlines()[1] == "/mine/"
    finally:
        package.unlink()


def remember(home, uplink):
    data_folder(home).mkdir(parents=True)
    (data_folder(home) / "uplink.txt").write_text(f"{uplink}\n")


def before(home):
    """The folder from the time when the mod had another name."""
    mac = home / "Library/Application Support/Onlink Plus"
    return mac if (home / "Library").exists() else home / ".onlink-plus"


@pytest.fixture
def agent(programs, home, tmp_path):
    (before(home) / "users").mkdir(parents=True)
    (before(home) / "users/Somebody.db").write_bytes(b"an agent\r\n\x1a\0" * 9999)
    (before(home) / "uplink.txt").write_text(f"{installed(tmp_path / 'Uplink')}\n")
    package = programs / "reconnected.dat"
    package.write_text("only its presence counts here")
    yield "users/Somebody.db"
    package.unlink()


def test_agents_of_the_old_folder_are_taken_over_once(programs, home, agent):
    old, new = before(home) / agent, data_folder(home) / agent
    data = old.read_bytes()
    assert start(programs, home).returncode == 0  # it knows where Uplink is, too
    assert new.read_bytes() == data == old.read_bytes()
    new.write_text("played on")
    assert start(programs, home).returncode == 0
    assert new.read_text() == "played on" and old.read_bytes() == data
    assert not list(new.parents[2].glob("*.part"))


def test_agents_are_not_lost_when_they_cannot_be_copied(programs, home, agent):
    old = before(home) / agent
    old.chmod(0)
    done = start(programs, home)
    assert done.returncode == 0 and done.stdout.splitlines()[1] == f"{before(home)}/"
    assert not data_folder(home).exists()
    old.chmod(0o600)
    assert start(programs, home).stdout.splitlines()[1] == f"{data_folder(home)}/"
    assert (data_folder(home) / agent).read_bytes() == old.read_bytes()
