"""reconnected.dat: only files of this mod, and with an installed Uplink every file of the game."""

import re
import difflib
import io
import shutil
import subprocess
import zipfile
from array import array
from pathlib import Path

import pytest
from PIL import Image, ImageChops, ImageStat

from modtools import moddata
from modtools.inputs import BASE, InputError, public_root, workspace
from tests.test_owned import STEAM, installed

PORT = public_root() / "port"
REAL = workspace() / BASE / "Installer/data"
STEAM_DATA = STEAM / "Uplink.app/Contents/Resources"
pytestmark = [
    pytest.mark.inputs,
    pytest.mark.xdist_group("moddata"),
    pytest.mark.skipif(shutil.which("c++") is None, reason="no C++ compiler"),
]
VERSIONS = [
    "gog",  # the same archives as in the developer source
    pytest.param("steam", marks=pytest.mark.skipif(not STEAM.is_dir(), reason="needs Steam's")),
]


def entries(folder: Path) -> dict[str, list[tuple[int, bytes]]]:
    """Every file in the archives of an installed Uplink, with its checksum."""
    found: dict[str, list[tuple[int, bytes]]] = {}
    for path in sorted(folder.glob("*.dat"), key=lambda p: ("patch" in p.name, p.name)):
        data = path.read_bytes()
        for mark, head in ((b"REDSHIRT\0", 9), (b"REDSHRT2\0", 29)):
            if data.startswith(mark):
                data = data[head:].translate(bytes((i - 128) % 256 for i in range(256)))
        if not data.startswith(b"PK"):
            continue
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            for info in archive.infolist():
                if info.file_size:
                    entry = (info.CRC, archive.read(info))
                    found.setdefault(info.filename.lower(), []).append(entry)
    return found


def picture(data: bytes) -> Image.Image:
    """In 8 bits for each colour, as the game sees it."""
    image = Image.open(io.BytesIO(data))
    if image.mode.startswith("I"):
        high = bytes(v >> 8 for v in array("i", image.convert("I").tobytes()))
        return Image.frombytes("L", image.size, high)
    return image if image.mode in ("L", "RGB", "RGBA") else image.convert("RGB")


def edits(old: bytes, new: bytes) -> bytes:
    """Lines of the old text to repeat and new ones between them, see files.cpp.

    The line ends of Windows in the old text do not count.
    """
    old = old.replace(b"\r\n", b"\n")
    before, after = (data.split(b"\n") for data in (old, new))
    before, after = ([line + b"\n" for line in lines[:-1]] + lines[-1:] for lines in (before, after))
    out = []
    matcher = difflib.SequenceMatcher(None, before, after, autojunk=False)
    for kind, a, b, c, d in matcher.get_opcodes():
        if kind == "equal":
            out.append(b"=%d %d\n" % (a, b - a))
        elif d > c:
            out.append(b"+%d\n" % (d - c) + b"".join(after[c:d]))
            if not out[-1].endswith(b"\n"):
                out[-1] += b"\n-\n"  # the text ends without a line end
    return b"".join(out)


@pytest.fixture(scope="module")
def package(tmp_path_factory):
    out = tmp_path_factory.mktemp("package") / moddata.PACKAGE
    moddata.write(out)
    return out


@pytest.fixture(scope="module")
def wanted():
    return [name for name, *_ in moddata.rows(PORT / "data")]


@pytest.fixture(scope="module")
def tool(tmp_path_factory):
    out = tmp_path_factory.mktemp("tool") / "files"
    files = [PORT / f"common/{name}.cpp" for name in ("files_test", "files", "zip", "picture")]
    checks = ["-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined", "-fno-sanitize-recover"]
    includes = [f"-I{PORT / name}" for name in ("owned", "common")]
    command = ["c++", "-std=c++17", "-O1", *checks, *includes, *files, PORT / "owned/owned.cpp"]
    subprocess.run([*command, "-o", out], check=True)
    return out


@pytest.fixture(scope="module", params=VERSIONS)
def made(request, tool, package, tmp_path_factory):
    folder = tmp_path_factory.mktemp(request.param)
    uplink = STEAM
    if request.param == "gog":
        uplink = installed(folder / "Uplink")
        for name in ("data", "fonts", "music", "patch", "patch2", "patch3"):
            shutil.copy(REAL / f"{name}.dat", uplink)
    done = subprocess.run([tool, uplink, package, folder / "out"], capture_output=True, text=True)
    assert done.returncode == 0, done.stdout + done.stderr
    return request.param, folder / "out", done.stdout.splitlines()


def test_every_file_of_the_game_is_there_in_the_same_order(made, wanted):
    assert made[2] == wanted


def test_every_file_is_of_the_right_kind(made, wanted):
    kinds = {".png": b"\x89PNG", ".wav": b"RIFF", ".ttf": b"\0\1\0\0"}
    for name in wanted:
        data = (made[1] / name).read_bytes()
        assert data and data.startswith(kinds.get(Path(name).suffix, b"")), name


def test_the_logo_is_the_one_of_the_installed_uplink(made):
    theirs = entries(REAL)["graphics/mainmenu/uplinklogo.tif"][-1][1]
    ours = picture((made[1] / "graphics/mainmenu/uplinklogo.png").read_bytes())
    assert ours.convert("RGB").tobytes() == picture(theirs).convert("RGB").tobytes()


def folders():
    return [REAL, *([STEAM_DATA] if STEAM_DATA.is_dir() else [])]


@pytest.mark.parametrize("folder", folders(), ids=lambda f: "gog" if f == REAL else "steam")
def test_nothing_in_the_package_is_a_file_of_uplink(package, folder):
    theirs = entries(folder)
    raw = {data for versions in theirs.values() for _, data in versions}
    pictures = {}
    for name, versions in theirs.items():
        if name.endswith(".tif"):
            for _, data in versions:
                image = picture(data).convert("RGB")
                pictures.setdefault(image.size, []).append((name, image))
    with zipfile.ZipFile(package) as archive:
        rows = [line.split("\t") for line in archive.read("list.txt").decode().splitlines()]
        kinds = {row[0]: row[1] for row in rows}
        assert set(archive.namelist()) - {"list.txt"} == {n for n in kinds if kinds[n] != "uplink"}
        for name in archive.namelist():
            data = archive.read(name)
            assert data not in raw, name
            if name.endswith(".png") and kinds[name] == "own":
                image = picture(data).convert("RGB")
                for other, theirs_too in pictures.get(image.size, []):
                    off = sum(ImageStat.Stat(ImageChops.difference(image, theirs_too)).mean) / 3
                    assert off > 1, (name, other)


def test_damaged_package_is_named(tool, package, tmp_path):
    uplink = installed(tmp_path / "Uplink")
    for name, damage in (("cut", lambda d: d[:-3000]), ("byte", lambda d: d[:5000] + b"?" + d[5001:])):
        (tmp_path / name).write_bytes(damage(package.read_bytes()))
        command = [tool, uplink, tmp_path / name, tmp_path / "out"]
        done = subprocess.run(command, capture_output=True, text=True)
        assert done.returncode == 1 and "damaged" in done.stdout, done.stderr


def test_uplink_without_an_archive_is_named(tool, package, tmp_path):
    uplink = installed(tmp_path / "Uplink")  # without music, fonts, names and patches
    done = subprocess.run([tool, uplink, package, tmp_path / "out"], capture_output=True, text=True)
    assert done.returncode == 1 and "lacks" in done.stdout


def test_game_takes_every_file_into_its_table(package, wanted, tmp_path):
    """Its loop leaves out the last entry, which stands for the end of data.dat."""
    main = """
        #include <cstdio>
        #include "unrar.h"
        char *PortStart ( char ** );
        int main ( int, char **argv )
        {
            char *savepath = argv [2];
            PortStart ( &savepath );
            UncompressedArchive *archive = new UncompressedArchive ( argv [1], NULL );
            for ( size_t i = 0; i < archive->m_numFiles - 1; ++i )
                printf ( "%s %d\\n", archive->m_files [i]->m_filename, archive->m_files [i]->m_size > 0 );
        }
    """
    (tmp_path / "main.cpp").write_text(main)
    names = ("files", "zip", "picture", "places")
    files = [tmp_path / "main.cpp", PORT / "game/start.cpp", PORT / "owned/owned.cpp"]
    files += [PORT / f"common/{name}.cpp" for name in names]
    includes = [f"-I{PORT / name}" for name in ("owned", "common")]
    includes.append(f"-I{workspace() / 'inputs/uplink155/contrib/unrar'}")
    subprocess.run(["c++", "-std=c++17", *includes, *files, "-o", tmp_path / "game"], check=True)
    shutil.copy(package, tmp_path / moddata.PACKAGE)
    uplink = installed(tmp_path / "Uplink")
    for name in ("data", "fonts", "music", "patch", "patch2", "patch3"):
        shutil.copy(REAL / f"{name}.dat", uplink)
    home = tmp_path / "home"
    for folder in (home / ".uplink-reconnected", home / "Library/Application Support/Uplink Reconnected"):
        folder.mkdir(parents=True)
        (folder / "uplink.txt").write_text(f"{uplink}\n")
    command = [tmp_path / "game", tmp_path / moddata.PACKAGE, "/mine/"]
    done = subprocess.run(command, capture_output=True, text=True, env={"HOME": str(home)})
    assert done.returncode == 0, done.stderr
    assert done.stdout.splitlines() == [f"{name} 1" for name in wanted]


@pytest.mark.parametrize("change", ["middle", "end", "no line end", "shorter"])
def test_edited_text_comes_back(tool, tmp_path, change):
    name = "data/companyb.txt"
    checksum, old = entries(REAL)[name][-1]
    lines = old.replace(b"\r\n", b"\n").split(b"\n")
    new = {
        "middle": [*lines[:5], b"new", *lines[7:]],
        "end": [*lines, b"new", b""],
        "no line end": [*lines, b"new"],
        "shorter": lines[3:-4],
    }[change]
    new = b"\n".join(new)
    with zipfile.ZipFile(tmp_path / "own.dat", "w") as archive:
        archive.writestr("list.txt", f"{name}\tedit\t{name}\t{checksum:08x}\t0\n")
        archive.writestr(name, edits(old, new))
    uplink = installed(tmp_path / "Uplink")
    shutil.copy(REAL / "data.dat", uplink)
    subprocess.run([tool, uplink, tmp_path / "own.dat", tmp_path / "out"], check=True)
    assert (tmp_path / "out" / name).read_bytes() == new


def test_a_file_that_is_not_in_the_list_is_refused(tmp_path):
    (tmp_path / "data").mkdir()
    (tmp_path / "data/list.txt").write_text("a.txt\town\n")
    (tmp_path / "data/a.txt").write_text("mine")
    moddata.write(tmp_path / "good.dat", tmp_path / "data")
    (tmp_path / "data/b.txt").write_text("forgotten")
    with pytest.raises(InputError, match="b.txt"):
        moddata.write(tmp_path / "bad.dat", tmp_path / "data")


def test_pictures_carry_no_path_of_their_maker():
    """Some programs write the name of the source file into a picture, with the folders of its owner."""
    texts = {p.name: " ".join(Image.open(p).text.values()) for p in (PORT / "data").rglob("*.png")}
    assert {name: text for name, text in texts.items() if re.search(r"/Users/|[A-Z]:\\", text)} == {}


def test_every_picture_that_the_source_names_is_in_the_list(wanted):
    pictures = [name.removeprefix("graphics/") for name in wanted if name.startswith("graphics/")]
    source = workspace() / "private/uplink/uplink/src"
    named = set()
    for path in [*source.rglob("*.cpp"), *source.rglob("*.h")]:
        named |= set(re.findall(r'"([a-z_]+/[A-Za-z0-9_%/]+\.png|[a-z_]{3,}\.png)"', path.read_text(encoding="latin-1")))
    assert len(named) > 250
    patterns = {name: re.sub(r"%l?[a-z]", "[A-Za-z0-9]+", re.escape(name)) for name in named}
    missing = {name for name, pattern in patterns.items() if not any(re.fullmatch(pattern, p) for p in pictures)}
    assert missing == {"lan/session.png", "gateway/gateway_t%lu.png"}  # a system that no network has, and names without a file are left out
