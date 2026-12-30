"""The check that Uplink is installed. The game and the launcher use the same one."""

import shutil
import struct
import subprocess
import zipfile
from pathlib import Path

import pytest

from modtools.inputs import public_root, workspace

SOURCE = public_root() / "port/owned"
STEAM = Path.home() / "Library/Application Support/Steam/steamapps/common/Uplink"
REAL = workspace() / "inputs/uplink155/Installer/data"
ARCHIVES = ("graphics.dat", "sounds.dat", "loading.dat", "world.dat")

pytestmark = [
    pytest.mark.inputs,
    pytest.mark.skipif(shutil.which("c++") is None, reason="no C++ compiler"),
]


@pytest.fixture(scope="module")
def look(tmp_path_factory):
    program = tmp_path_factory.mktemp("owned") / "look"
    files = [SOURCE / "owned.cpp", SOURCE / "look.cpp", SOURCE.parent / "common/zip.cpp"]
    checks = ["-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined", "-fno-sanitize-recover", f"-I{SOURCE.parent / 'common'}"]
    subprocess.run(["c++", "-std=c++17", "-g", *checks, *files, "-o", program], check=True)

    def run(*arguments, home="/nowhere"):
        done = subprocess.run(
            [program, *map(str, arguments)], capture_output=True, text=True, env={"HOME": str(home)}
        )
        assert done.returncode in (0, 1), done.stderr
        return done.returncode == 0, done.stdout.strip()

    return run


PROGRAM = b"MZ" + bytes(200_000)  # what Windows starts begins with these two letters


def installed(folder, names=ARCHIVES):
    """A folder with Uplink's real archives and something that stands for its program."""
    folder.mkdir(parents=True, exist_ok=True)
    for name in names:
        shutil.copyfile(REAL / name, folder / name)
    (folder / "uplink.exe").write_bytes(PROGRAM)
    return folder


def changed(path, share):
    """The same archive, but this share of its entries has other contents."""
    with zipfile.ZipFile(path) as old:
        entries = [(i.filename, old.read(i)) for i in old.infolist() if i.file_size]
    with zipfile.ZipFile(path, "w") as new:
        for n, (name, data) in enumerate(entries):
            new.writestr(name, data + b"x" if n < share * len(entries) else data)


def test_installed_uplink_is_found(look, tmp_path):
    folder = installed(tmp_path / "Uplink")
    assert look(folder) == (True, str(folder))


@pytest.mark.parametrize("name", ["Games of mine", "Hry žluťoučké"])
def test_folder_may_have_any_name(look, tmp_path, name):
    assert look(installed(tmp_path / name))[0]


def test_mac_application_and_its_parent_are_found(look, tmp_path):
    data = installed(tmp_path / "Uplink.app/Contents/Resources")
    (tmp_path / "Uplink.app/Contents/MacOS").mkdir()
    (data / "uplink.exe").rename(tmp_path / "Uplink.app/Contents/MacOS/Uplink")
    assert look(tmp_path / "Uplink.app")[0]
    assert look(tmp_path)[0]


def test_names_may_have_capital_letters(look, tmp_path):
    folder = installed(tmp_path / "Uplink")
    (folder / "graphics.dat").rename(folder / "g")
    (folder / "g").rename(folder / "Graphics.DAT")
    assert look(folder)[0]


def test_other_release_with_a_few_changes_is_accepted(look, tmp_path):
    folder = installed(tmp_path / "Uplink")
    changed(folder / "graphics.dat", 0.08)
    assert look(folder)[0]


def test_other_archive_is_refused(look, tmp_path):
    folder = installed(tmp_path / "Uplink")
    changed(folder / "graphics.dat", 0.25)
    found, problem = look(folder)
    assert not found and "graphics.dat" in problem


@pytest.mark.parametrize("name", ARCHIVES)
def test_missing_archive_is_refused(look, tmp_path, name):
    folder = installed(tmp_path / "Uplink", [n for n in ARCHIVES if n != name])
    found, problem = look(folder)
    assert not found and name in problem


def test_archives_without_the_program_are_refused(look, tmp_path):
    folder = installed(tmp_path / "Uplink")
    (folder / "uplink.exe").rename(folder / "other.exe")
    found, problem = look(folder)
    assert not found and "program" in problem


@pytest.mark.parametrize("name", ["uplink-reconnected.exe", "Uplink-Reconnected"])
def test_this_mod_does_not_count_as_the_program(look, tmp_path, name):
    folder = installed(tmp_path / "Uplink")
    (folder / "uplink.exe").rename(folder / name)
    found, problem = look(folder)
    assert not found and "program" in problem


@pytest.mark.parametrize("size", [0, 1, 21, 22, 5000, -1, -30, -5000])
def test_damaged_archive_is_refused(look, tmp_path, size):
    folder = installed(tmp_path / "Uplink")
    path = folder / "sounds.dat"
    path.write_bytes(path.read_bytes()[:size])
    assert not look(folder)[0]


@pytest.mark.parametrize("field", ["count", "size", "offset", "name", "extra"])
def test_archive_that_lies_does_not_crash(look, tmp_path, field):
    folder = installed(tmp_path / "Uplink")
    data = bytearray((folder / "loading.dat").read_bytes())
    end = data.rindex(b"PK\5\6")
    table = struct.unpack_from("<I", data, end + 16)[0]
    where, form = {
        "count": (end + 8, "<HH"), "size": (end + 12, "<I"), "offset": (end + 16, "<I"),
        "name": (table + 28, "<H"), "extra": (table + 30, "<H"),
    }[field]  # fmt: skip
    struct.pack_into(form, data, where, *[2 ** (8 * struct.calcsize("<" + c)) - 1 for c in form[1:]])
    (folder / "loading.dat").write_bytes(data)
    look(folder)  # the sanitizers would end the program with another code


@pytest.mark.parametrize("kind", ["absent", "empty", "file"])
def test_no_folder_or_an_empty_one_is_refused(look, tmp_path, kind):
    path = tmp_path / "Uplink"
    if kind == "empty":
        path.mkdir()
    if kind == "file":
        path.write_text("x")
    assert not look(path)[0]


def test_steam_library_on_another_disk_is_searched(look, tmp_path):
    home, other = tmp_path / "home", tmp_path / "Second disk"
    installed(other / "steamapps/common/Uplink")
    for steam in ("Library/Application Support/Steam", ".local/share/Steam"):
        (home / steam / "steamapps").mkdir(parents=True)
        (home / steam / "steamapps/libraryfolders.vdf").write_text(
            '"libraryfolders"\n{\n\t"0"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n}\n' % other
        )
    found, where = look("--search", "", home=home)
    assert found and where == str(other / "steamapps/common/Uplink")


def test_remembered_folder_comes_first(look, tmp_path):
    for steam in ("Library/Application Support/Steam", ".local/share/Steam"):
        installed(tmp_path / steam / "steamapps/common/Uplink")
    folder = installed(tmp_path / "mine")
    assert look("--search", folder, home=tmp_path) == (True, str(folder))


def test_message_is_shown_when_nothing_is_found(look, tmp_path):
    found, text = look("--search", tmp_path / "gone", home=tmp_path)
    assert not found and "Uplink: Reconnected is a mod and needs Uplink by Introversion Software" in text
    assert "store.steampowered.com/app/1510" in text and "gog.com/en/game/uplink_hacker_elite" in text


def test_table_of_contents_alone_is_not_enough(look, tmp_path):
    """The names and checksums are public, the contents behind them are not."""
    folder = installed(tmp_path / "Uplink")
    data = bytearray((folder / "sounds.dat").read_bytes())
    table = struct.unpack_from("<I", data, data.rindex(b"PK\5\6") + 16)[0]
    data[:table] = bytes(table)
    (folder / "sounds.dat").write_bytes(data)
    found, problem = look(folder)
    assert not found and "sounds.dat" in problem


def test_contents_have_to_be_right(look, tmp_path):
    folder = installed(tmp_path / "Uplink")
    data = bytearray((folder / "graphics.dat").read_bytes())
    table = struct.unpack_from("<I", data, data.rindex(b"PK\5\6") + 16)[0]
    for place in range(table // 4, table * 3 // 4, 500):
        data[place] ^= 1
    (folder / "graphics.dat").write_bytes(data)
    assert not look(folder)[0]


def test_compressed_archives_are_read_too(look, tmp_path):
    folder = installed(tmp_path / "Uplink")
    for name in ("graphics.dat", "sounds.dat", "loading.dat"):
        with zipfile.ZipFile(folder / name) as old:
            entries = [(i.filename, old.read(i)) for i in old.infolist()]
        with zipfile.ZipFile(folder / name, "w", zipfile.ZIP_DEFLATED) as new:
            for entry, data in entries:
                new.writestr(entry, data)
    assert look(folder) == (True, str(folder))


def test_damaged_compressed_archive_does_not_crash(look, tmp_path):
    folder = installed(tmp_path / "Uplink")
    with zipfile.ZipFile(folder / "loading.dat") as old:
        entries = [(i.filename, old.read(i)) for i in old.infolist()]
    with zipfile.ZipFile(folder / "loading.dat", "w", zipfile.ZIP_DEFLATED) as new:
        for entry, data in entries:
            new.writestr(entry, data)
    data = bytearray((folder / "loading.dat").read_bytes())
    table = struct.unpack_from("<I", data, data.rindex(b"PK\5\6") + 16)[0]
    for place in range(50, table, 97):
        data[place] ^= 0x55
    (folder / "loading.dat").write_bytes(data)
    assert not look(folder)[0]


def test_demo_is_refused(look, tmp_path):
    """The free demo of Uplink lacks only world.dat."""
    folder = installed(tmp_path / "Uplink", [n for n in ARCHIVES if n != "world.dat"])
    (folder / "world.dat").write_bytes(b"REDSHIRT\0")
    found, problem = look(folder)
    assert not found and "world.dat" in problem


@pytest.mark.parametrize("name, data", [("uplink", bytes(200_000)), ("uplink-backup.zip", b"PK" + bytes(200_000))])
def test_other_file_named_uplink_is_no_program(look, tmp_path, name, data):
    folder = installed(tmp_path / "Uplink")
    (folder / "uplink.exe").unlink()
    (folder / name).write_bytes(data)
    found, problem = look(folder)
    assert not found and "program" in problem


@pytest.mark.parametrize("below", ["lib", "game", "game/lib"])
def test_linux_installations_have_a_folder_below(look, tmp_path, below):
    folder = installed(tmp_path / "uplink" / below)
    (folder / "uplink.exe").unlink()
    (folder / "uplink.bin.x86").write_bytes(b"\x7fELF" + bytes(200_000))
    assert look(tmp_path / "uplink")[0]


def test_steam_version_for_the_mac_has_no_world(look, tmp_path):
    data = installed(tmp_path / "Uplink/Uplink.app/Contents/Resources", ARCHIVES[:3])
    assert look(tmp_path / "Uplink")[0]
    (data / "sounds.dat").unlink()
    found, problem = look(tmp_path / "Uplink")
    assert not found and "sounds.dat" in problem


def test_reason_is_about_the_folder_with_the_archives(look, tmp_path):
    folder = installed(tmp_path / "Uplink/Uplink.app/Contents/Resources", ARCHIVES[:3])
    changed(folder / "graphics.dat", 0.5)
    assert "graphics.dat is not Uplink's" in look(tmp_path / "Uplink")[1]


@pytest.mark.skipif(not STEAM.is_dir(), reason="needs the Steam version")
def test_real_steam_version_is_accepted(look):
    assert look(STEAM)[0]
    assert look("--search", "", home=Path.home())[0]
