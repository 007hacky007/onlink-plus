"""The launcher: finds Uplink and the data, starts the game, says what is wrong."""

import os
import shutil
import subprocess

import pytest

from modtools.inputs import public_root, workspace
from tests.test_owned import installed

PORT = public_root() / "port"
WINDOWS = "x86_64-w64-mingw32-g++"
pytestmark = [
    pytest.mark.inputs,
    pytest.mark.xdist_group("launcher"),
    pytest.mark.skipif(shutil.which("c++") is None, reason="no C++ compiler"),
]
SOURCES = ["launcher/launcher.cpp", "owned/owned.cpp"]
SOURCES += [f"common/{name}.cpp" for name in ("places", "zip", "picture", "files")]
GAME = """
#include <cstdio>
#include <cstdlib>
#include <cstring>
int main ( int argc, char **argv )
{
	printf ( "launcher %s\\n", getenv ( "MOD_LAUNCHER" ) );
	for ( int i = 1; i < argc; ++i ) printf ( "[%s]\\n", argv [i] );
	if ( argc < 2 ) return 0;
	bool ends = !strcmp ( argv [1], "fail" ) || !strcmp ( argv [1], "crash" );
	if ( ends && argc > 2 && !freopen ( argv [2], "w", stderr ) ) return 9;	// as the game does with its log
	if ( !strcmp ( argv [1], "fail" ) ) {
		for ( int i = 1; i <= 40; ++i ) fprintf ( stderr, "line %d\\n", i );
		return 7;
	}
	if ( !strcmp ( argv [1], "crash" ) ) {
		fprintf ( stderr, "the reason\\n" );
		fflush ( stderr );
		abort ();
	}
	return 0;
}
"""


class Computer:
    """The launcher, a game that only tells its arguments, and a home folder of its own."""

    def __init__(self, folder, windows):
        # The prefix belongs to these tests alone. It is kept, as making it takes a while.
        self.windows, self.end = windows, ".exe" if windows else ""
        self.programs, self.home = folder / "programs", folder / "home of ž"
        for path in (self.programs, self.home):
            path.mkdir()
        tiny = next((workspace() / "inputs/port").glob("tinyfiledialogs-*/*/tinyfiledialogs.c"))
        (folder / "game.cpp").write_text(GAME)
        compiler = WINDOWS if windows else "c++"
        c = [compiler.replace("g++", "gcc") if windows else "cc", "-w", "-c", tiny]
        subprocess.run([*c, "-o", folder / "tiny.o"], check=True)
        checks = ["-Wall", "-Wextra", "-Werror", "-std=c++17"]
        more = ["-static", "-lole32", "-lcomdlg32", "-lshell32", "-luuid"] if windows else []
        if not windows:
            checks.append("-fsanitize=address,undefined")
        includes = [f"-I{PORT / name}" for name in ("owned", "common")] + [f"-I{tiny.parent}"]
        files = [PORT / f for f in SOURCES]
        out = self.programs / f"uplink-reconnected{self.end}"
        command = [compiler, *checks, *includes, *files, folder / "tiny.o", "-o", out, *more]
        subprocess.run(command, check=True)
        game = self.programs / f"reconnected-game{self.end}"
        extra = ["-static"] if windows else []
        subprocess.run([compiler, folder / "game.cpp", "-o", game, *extra], check=True)
        self.prefix = workspace() / "private/analysis/scratch/port/wine"
        if windows and self.prefix.is_dir():
            for folder in (self.data, self.before):
                shutil.rmtree(folder, ignore_errors=True)

    @property
    def data(self):
        if self.windows:
            # Wine sets APPDATA by itself
            return next(self.prefix.glob("drive_c/users/*/AppData/Roaming")) / "Uplink Reconnected"
        mac = self.home / "Library/Application Support/Uplink Reconnected"
        return mac if os.uname().sysname == "Darwin" else self.home / ".uplink-reconnected"

    @property
    def before(self):
        """The folder from the time when the mod had another name."""
        return self.data.with_name(".onlink-plus" if self.data.name.startswith(".") else "Onlink Plus")

    def path(self, path):
        return "Z:" + str(path).replace("/", "\\") if self.windows else str(path)

    def run(self, *arguments, folder=None):
        command = [self.programs / f"uplink-reconnected{self.end}", "--console", *arguments]
        env = {"HOME": str(self.home), "PATH": os.environ["PATH"]}
        if self.windows:
            env |= {"WINEPREFIX": str(self.prefix), "WINEDEBUG": "-all"}
            env |= {"WINEDLLOVERRIDES": "mscoree,mshtml=", "LC_ALL": "en_US.UTF-8"}
            command = ["wine", *command]
        done = subprocess.run(command, capture_output=True, env=env, timeout=300, cwd=folder)
        text = (done.stdout + done.stderr).decode().replace("\r\n", "\n")
        return done.returncode, text


def pick(name):
    wine = shutil.which("wine") and shutil.which(WINDOWS) and (workspace() / "private").exists()
    skip = pytest.mark.skipif(name == "windows" and not wine, reason="needs Wine and MinGW")
    return pytest.param(name, marks=skip)


@pytest.fixture(params=[pick("here"), pick("windows")])
def computer(request, tmp_path):
    return Computer(tmp_path, request.param == "windows")


def ready(computer, tmp_path):
    uplink = installed(tmp_path / "Uplink ž")
    (computer.programs / "reconnected.dat").write_text("only its presence counts here")
    code, text = computer.run("--uplink", computer.path(uplink), "--check")
    assert code == 0, text
    return uplink


def test_nothing_starts_without_uplink(computer):
    (computer.programs / "reconnected.dat").write_text("only its presence counts here")
    code, text = computer.run()
    assert code == 3
    assert "Uplink" in text and "Introversion" in text
    assert not (computer.data / "launcher.log").exists()


def test_folder_without_uplink_is_refused_and_not_remembered(computer, tmp_path):
    (tmp_path / "empty").mkdir()
    code, _ = computer.run("--uplink", computer.path(tmp_path / "empty"))
    assert code == 3
    assert not (computer.data / "uplink.txt").exists()


def test_uplink_is_remembered_and_arguments_are_passed_on(computer, tmp_path):
    uplink = ready(computer, tmp_path)
    remembered = (computer.data / "uplink.txt").read_text(encoding="utf-8").strip()
    assert remembered == computer.path(uplink)
    code, text = computer.run("--", "a b", 'c"d', "e\\", "")
    assert code == 0, text
    log = (computer.data / "launcher.log").read_text(encoding="utf-8").splitlines()
    assert log == ["launcher 1", "[a b]", '[c"d]', "[e\\]", "[]"]


def test_agents_of_the_old_folder_are_there(computer, tmp_path):
    uplink = installed(tmp_path / "Uplink")
    (computer.programs / "reconnected.dat").write_text("only its presence counts here")
    (computer.before / "users").mkdir(parents=True)
    (computer.before / "users/Somebody.db").write_bytes(b"an agent\r\n\x1a\0" * 9999)
    code, text = computer.run("--check", "--uplink", computer.path(uplink))
    assert code == 0, text
    for folder in (computer.data, computer.before):
        assert (folder / "users/Somebody.db").read_bytes() == b"an agent\r\n\x1a\0" * 9999


def test_missing_file_of_the_mod_is_named(computer, tmp_path):
    uplink = installed(tmp_path / "Uplink")
    code, text = computer.run("--uplink", computer.path(uplink))
    assert code == 4
    assert "reconnected.dat" in text


def test_other_files_in_the_folder_stay(computer, tmp_path):
    (computer.data / "users").mkdir(parents=True)
    (computer.data / "users/agent.usr").write_text("agent")
    ready(computer, tmp_path)
    assert (computer.data / "users/agent.usr").read_text() == "agent"


def test_end_of_the_log_is_shown_after_an_error(computer, tmp_path):
    ready(computer, tmp_path)
    code, text = computer.run("--", "fail")
    assert code == 7
    assert "line 40" in text and "line 5\n" not in text and "launcher.log" in text


@pytest.mark.parametrize("how", ["fail", "crash"])
def test_log_of_the_game_itself_is_shown(computer, tmp_path, how):
    """The game sends its errors into the file log, so the output that the launcher gets is empty."""
    ready(computer, tmp_path)
    log = computer.data / "log"
    log.write_text("of an earlier start\n")
    code, text = computer.run("--", how, computer.path(log))
    assert code != 0
    assert ("line 40" if how == "fail" else "the reason") in text
    assert "of an earlier start" not in text
    assert "whole text is in" in text and text.rstrip().endswith("log")


def test_log_of_an_earlier_start_is_not_shown(computer, tmp_path):
    ready(computer, tmp_path)
    (computer.data / "log").write_text("of an earlier start\n")
    code, text = computer.run("--", "fail")
    assert code == 7 and "line 40" in text and "of an earlier start" not in text


def test_folder_is_remembered_with_its_whole_path(computer, tmp_path):
    uplink = installed(tmp_path / "Uplink")
    (computer.programs / "reconnected.dat").write_text("only its presence counts here")
    assert computer.run("--uplink", "Uplink", "--check", folder=tmp_path)[0] == 0
    remembered = (computer.data / "uplink.txt").read_text(encoding="utf-8").strip()
    assert remembered.replace("/", "\\") == computer.path(uplink).replace("/", "\\")


def test_failure_to_remember_is_said(computer, tmp_path):
    uplink = installed(tmp_path / "Uplink")
    (computer.programs / "reconnected.dat").write_text("only its presence counts here")
    (computer.data / "uplink.txt").mkdir(parents=True)
    code, text = computer.run("--uplink", computer.path(uplink), "--check")
    assert code == 6 and "uplink.txt" in text


SCRIPT = r"""#!/bin/sh
# Answers like osascript: 1 only for the button Yes, 0 for OK
echo "$*" >> "$ANSWERS/asked"
case "$*" in
*"choose folder"*) cat "$ANSWERS/folder" ;;
*'"No", "Yes"'*) echo 1 ;;
*) echo 0 ;;
esac
"""


@pytest.mark.skipif(os.uname().sysname != "Darwin", reason="the dialogs of a Mac")
def test_player_is_asked_for_uplink_and_the_game_starts(tmp_path):
    computer, answers = Computer(tmp_path, False), tmp_path / "answers"
    answers.mkdir()
    (answers / "osascript").write_text(SCRIPT)
    (answers / "osascript").chmod(0o755)
    (answers / "folder").write_text(f"{installed(tmp_path / 'Uplink')}\n")
    (computer.programs / "reconnected.dat").write_text("only its presence counts here")
    path = f"{answers}:/usr/bin:/bin"
    env = {"HOME": str(computer.home), "PATH": path, "ANSWERS": str(answers)}
    done = subprocess.run([computer.programs / "uplink-reconnected"], env=env, capture_output=True, text=True)
    asked = (answers / "asked").read_text()
    assert done.returncode == 0, (done.stdout, done.stderr, asked)
    assert "choose folder" in asked
    assert (computer.data / "launcher.log").read_text().startswith("launcher 1")


def test_missing_game_is_named(computer, tmp_path):
    ready(computer, tmp_path)
    (computer.programs / f"reconnected-game{computer.end}").unlink()
    code, text = computer.run()
    assert code == 5
    assert "reconnected-game" in text


def test_unknown_option_shows_the_options(computer):
    code, text = computer.run("--skip")
    assert code == 2
    assert "--uplink" in text and "--skip" in text
