"""Make reconnected.dat out of port/data: the files of this mod, and where in Uplink the others are.

list.txt has a line for every file that the game can ask for, with tabs between:

    NAME  own                                      the file is in port/data
    NAME  uplink  FILES  CHECKSUM  CHANNELS        it comes out of the player's Uplink
    NAME  change  FILE   CHECKSUM  CHANNELS        a picture of Uplink plus NAME.change, byte by byte
    NAME  edit    FILE   CHECKSUM  CHANNELS        a text of Uplink with the steps in NAME.edit

FILES are names in Uplink's archives with | between them, the best first. To replace a picture
or a text, put the whole file into port/data and make its line "own". Never put a file of
Uplink there: a test compares them.
"""

import zipfile
from pathlib import Path

from modtools.inputs import InputError, public_root

PACKAGE = "reconnected.dat"  # as in port/common/files.cpp
DATA = "port/data"
STORED = {"own": "", "change": ".change", "edit": ".edit"}


def rows(folder: Path) -> list[list[str]]:
    lines = (folder / "list.txt").read_text(encoding="utf-8").splitlines()
    return [line.split("\t") for line in lines if line]


def write(out: Path, folder: Path | None = None) -> None:
    """Pack the folder. Every file in it has to be in the list, and the other way round."""
    folder = folder or public_root() / DATA
    files = {"list.txt": folder / "list.txt"}
    for name, kind, *_ in rows(folder):
        if kind != "uplink":
            files[name] = folder / f"{name}{STORED[kind]}"
    there = {path for path in folder.rglob("*") if path.is_file() and path.name != ".DS_Store"}
    if wrong := there ^ set(files.values()):
        raise InputError(f"{min(wrong).relative_to(folder)}: not in {DATA} and in its list.txt")
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
        for name, path in files.items():
            archive.writestr(zipfile.ZipInfo(name), path.read_bytes(), zipfile.ZIP_DEFLATED)
