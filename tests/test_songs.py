"""Songs: whose they are, that each one plays to its end, and what becomes of older settings."""

import re
import shutil
import sqlite3
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import pytest

from modtools.inputs import public_root, workspace
from modtools.moddata import rows
from modtools.port import LIBRARIES, fetch, read_libraries
from tests.jobs import LEAVE, NEW_GAME, play_steps, said, with_music
from tests.test_play import play

pytestmark = [pytest.mark.xdist_group("songs")]
MUSIC = public_root() / "port/data/music"
OURS = ["nightmail.xm", "outbreak.ogg", "genertater.ogg", "ambipur.ogg", "laboratorious.ogg", "swimmernation.ogg",
        "tira.ogg", "listeningpost.ogg"]  # fmt: skip
UPLINKS = ["bluevalley", "a94final", "myst2", "mystique", "serenity", "symphonic"]
GONE = ["003", "clouds", "ingmae2", "myst3", "pink", "plugnfuk", "sas", "strange", "ultra"]
OTHERS = {"outbreak": ("Andreas Viklund", "4.0"), "genertater": ("OverCoat", "3.0"), "laboratorious": ("OverCoat", "3.0"),
          "ambipur": ("Prop", "3.0"), "swimmernation": ("Prop", "3.0"), "tira": ("Toni Keskitalo", "3.0")}  # fmt: skip
DEFAULT = ["nightmail", "bluevalley", "outbreak", "a94final", "genertater", "myst2", "ambipur", "mystique", "laboratorious",
           "serenity", "swimmernation", "symphonic", "tira", "listeningpost"]  # fmt: skip
OPTIONS = ".uplink-reconnected/options.db"


def names(line):
    """Without folder and ending, out of "list: music/tira.ogg ..." """
    return [Path(file).stem for file in line.split(": ", 1)[1].split() if "/" in file]


def test_only_songs_that_we_may_pass_on():
    assert {path.name for path in MUSIC.iterdir()} == set(OURS)
    listed = {row[0].removeprefix("music/"): row[1] for row in rows(public_root() / "port/data") if row[0].startswith("music/")}
    assert listed == {name: "own" for name in OURS} | {f"{name}.uni": "uplink" for name in UPLINKS}


def test_musicians_are_named():
    """CC BY wants the name, the title, the licence with its address, where it comes from, and that it was changed."""
    notice, readme, package = ((public_root() / name).read_text() for name in ("NOTICE", "README.md", "port/README.txt"))
    for song, (artist, version) in OTHERS.items():
        tags = (MUSIC / f"{song}.ogg").read_bytes()[:4096]
        assert f"ARTIST={artist}".encode() in tags and f"licenses/by/{version}/".encode() in tags
        title = re.search(rb"TITLE=([\w ]+?)[\x00-\x1f]", tags)[1].decode()
        for text in (notice, package):
            assert title in text and artist in text and f"creativecommons.org/licenses/by/{version}/" in text
            assert "archive.org/details/" in text and "22050 Hz" in text
        assert artist in readme


@pytest.fixture(scope="module")
def folder(tmp_path_factory):
    return tmp_path_factory.mktemp("songs")


@pytest.fixture(scope="module")
def first(folder):
    """A new player: which songs there are, and every one until it ends, with two of the player's own."""
    before = play(folder, "first", NEW_GAME + "check world songs list\n" + LEAVE, with_music(folder))
    own = folder / "own"
    shutil.copytree(before[1], own, symlinks=True)
    shutil.copy(MUSIC / "tira.ogg", own / ".uplink-reconnected/music/Mine too.ogg")
    shutil.copy(MUSIC / "nightmail.xm", own / ".uplink-reconnected/music/mine.xm")
    (own / ".uplink-reconnected/music/cover.jpg").write_bytes(b"no song")
    change(own, {"Mine too.ogg (user)": 1, "mine.xm (user)": 2, "serenity": 3}, DEFAULT + GONE)
    with ThreadPoolExecutor(2) as pool:
        users = pool.submit(play_steps, folder, "check world songs list\ncheck world songs play\n", own, "own-songs")
        credits = pool.submit(play_steps, folder, "check world songs credits\n", before[1], "credits")
        return before, users.result(), credits.result()


def change(home, on, off=()):
    """Other songs in the options of a player."""
    with sqlite3.connect(home / OPTIONS) as database:
        database.execute("DELETE FROM option WHERE name LIKE 'playlist%'")
        both = {**dict.fromkeys(off, 0), **on}
        database.executemany("INSERT INTO option (name, value) VALUES (?, ?)", [(f"playlist_{n}", v) for n, v in both.items()])
    database.close()


@pytest.mark.container
@pytest.mark.inputs
def test_new_player_hears_all_of_them(first):
    assert names(said(first[0][0], "check songs")[0]) == DEFAULT


@pytest.mark.container
@pytest.mark.inputs
def test_credits_in_the_game(first):
    lines = [line.removeprefix("file ").split(";") for line in said(first[2][0], "check songs")]
    assert [Path(file).stem for file, _, _ in lines] == DEFAULT
    credits = {Path(file).stem: (title, credit) for file, title, credit in lines}
    for song, (artist, version) in OTHERS.items():
        title, credit = credits[song]
        assert title.endswith(f" - {artist}") and credit.startswith(f"{artist}, CC BY {version}, archive.org/details/")
    assert credits["serenity"] == ("serenity", "") and credits["nightmail"] == ("Night Mail - Uplink: Reconnected", "")


@pytest.mark.container
@pytest.mark.inputs
def test_every_song_plays_to_its_end(first):
    found = dict(line.removeprefix("play ").rsplit(": ", 1) for line in said(first[1][0], "check songs") if line.startswith("play"))
    wanted = {f"music/{name}": "recording, ends" if name.endswith("ogg") else "module, goes on" for name in OURS}
    wanted |= {f"music/{name}.uni": "module, goes on" for name in UPLINKS}
    assert found == wanted | {"music/Mine too.ogg": "recording, ends", "music/mine.xm": "module, goes on"}


@pytest.mark.container
@pytest.mark.inputs
def test_songs_of_the_player(first):
    """From their folder, and only what can be played."""
    assert said(first[1][0], "check songs")[0] == "list: music/Mine too.ogg music/mine.xm music/serenity.uni"


NEW = [name for name in DEFAULT if name not in UPLINKS]
OLDER = {
    # What was on, and off, and what is heard then
    "default": (["clouds", "myst3", "bluevalley", "a94final", "ingmae2", "myst2", "mystique", "strange", "serenity", "symphonic"], [], set(DEFAULT)),
    "classic": (UPLINKS, GONE, UPLINKS),  # wanted only Uplink's own
    "mod": (["ingmae2", "003", "sas", "strange"], UPLINKS, NEW),
    "hole": (["tira", "nobody", "serenity"], [], ["tira", "serenity"]),
    "lost": (["nobody"], UPLINKS, DEFAULT),
    "silence": ([], DEFAULT + GONE, []),
}


@pytest.fixture(scope="module")
def older(folder, first):
    def start(name):
        home = folder / f"older-{name}"
        shutil.copytree(first[0][1], home, symlinks=True)
        on, off, _ = OLDER[name]
        change(home, {song: place for place, song in enumerate(on, 1)}, off)
        heard = []
        for turn in range(2):  # the second start changes nothing
            report, home = play_steps(folder, "check world songs list\n", home, f"older-{name}-{turn}")
            heard.append(names(said(report, "check songs")[0]))
        return heard

    with ThreadPoolExecutor(3) as pool:
        return dict(zip(OLDER, pool.map(start, OLDER), strict=True))


@pytest.mark.container
@pytest.mark.inputs
@pytest.mark.parametrize("name", OLDER)
def test_older_settings(older, name):
    once, again = older[name]
    wanted = OLDER[name][2]
    assert once == again and (set(once) == wanted if isinstance(wanted, set) else once == wanted)
    assert len(once) == len(set(once))


@pytest.fixture(scope="module")
def converter(tmp_path_factory):
    libraries = fetch(workspace() / "inputs/port", read_libraries(LIBRARIES))
    out = tmp_path_factory.mktemp("converter") / "recording"
    includes = [f"-I{libraries[name] / 'include'}" for name in ("libogg", "libvorbis")]
    files = [public_root() / f"port/common/{name}.c" for name in ("recording", "recording_test")]
    checks = ["-Wall", "-Wextra", "-Wno-unused-variable", "-fsanitize=address,undefined", "-fno-sanitize-recover"]
    subprocess.run(["cc", "-O1", *checks, *includes, *files, "-lm", "-o", out], check=True)
    return out


@pytest.mark.inputs
@pytest.mark.parametrize("channels", [1, 2, 6])
@pytest.mark.parametrize("rate", [8000, 22050, 32000, 44100, 48000, 96000, 192000])
def test_recordings_of_any_rate_do_not_crackle(converter, rate, channels):
    """A tone comes out as the same tone, also where two pieces meet."""
    done = subprocess.run([converter, str(rate), str(channels)], capture_output=True, text=True, timeout=60)
    assert done.returncode == 0, done.stderr
    frames, off = (int(number) for number in re.findall(r"\d+", done.stdout))
    assert abs(frames - 3 * 22050) <= 2 and off <= 20  # of 20000


@pytest.mark.inputs
@pytest.mark.parametrize(("rate", "channels"), [(0, 2), (-5, 2), (192001, 2), (10000000, 1), (2147483647, 2), (44100, 0)])
def test_recordings_with_impossible_numbers_just_end(converter, rate, channels):
    """A damaged or hostile file says anything. The song ends, and nothing is read or written outside of the buffers."""
    done = subprocess.run([converter, str(rate), str(channels)], capture_output=True, text=True, timeout=20)
    assert (done.returncode, done.stdout) == (0, "0 frames, 0 off\n"), done.stderr[:500]
