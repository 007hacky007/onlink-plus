"""Link a whole source tree into a program."""

import shutil
import tempfile
from pathlib import Path

from modtools import drive
from modtools.build import BuildError, run_in_container
from modtools.drive import Step
from modtools.inputs import public_root
from modtools.libraries import SYSTEM, compile_libraries
from modtools.objects import compile_tree

Objects = dict[str, dict[str, Path]]


def _objects(ws: Path, tree: Path, port: bool = False) -> Objects:
    game, errors = compile_tree(ws, tree, port=port)
    libraries, failed = compile_libraries(ws, tree)
    if errors | failed:
        messages = (f"{name}: {error}" for name, error in (errors | failed).items())
        raise BuildError("\n".join(messages))
    return {"game": game, "libraries": libraries}


def _link(
    ws: Path,
    tree: Path,
    objects: Objects,
    out: Path,
    steps: list[Step] | None = None,
    port: dict[str, Path] | None = None,
) -> None:
    with tempfile.TemporaryDirectory() as scratch:
        for place, files in objects.items():
            (Path(scratch) / place).mkdir()
            for name, path in files.items():
                shutil.copyfile(path, Path(scratch) / place / (name.replace("/", "_") + ".o"))
        if steps is not None:
            (Path(scratch) / "driver.cpp").write_text(drive.source(steps))
        (Path(scratch) / "out").mkdir()
        script, mounts = public_root() / "container/link.sh", {}
        if port:
            script = public_root() / "port/linux/link.sh"
            mounts = {"/port": public_root() / "port", **port}
        run_in_container(
            tree,
            ["bash", "/link.sh", *SYSTEM],
            {"/link.sh": script, "/objects": Path(scratch), **mounts},
            writable=Path(scratch) / "out",
        )
        if port:
            shutil.copytree(Path(scratch) / "out", out)
        else:
            shutil.copy(Path(scratch) / "out/linked", out)  # stays executable


def link_tree(ws: Path, tree: Path, out: Path, steps: list[Step] | None = None) -> None:
    """Write the linked program to out. It is never run here.

    With steps it clicks and types by itself, see drive.py.
    """
    _link(ws, tree, _objects(ws, tree), out, steps)


def link_port(ws: Path, tree: Path, dialogs: Path, libraries: Path, out: Path) -> None:
    """Make a folder with the game for players, the launcher and their libraries.

    The game refuses to start without Uplink. Dialogs is the source of tinyfiledialogs,
    libraries the folder that port/linux/libraries.sh filled.
    """
    objects = _objects(ws, tree, port=True)
    # The files come out of Uplink's archives and the mod's own, see port/game/start.cpp
    for name in [name for name in objects["libraries"] if "unrar" in name.lower()]:
        del objects["libraries"][name]
    del objects["game"]["lib/redshirt/hash.cpp"]  # link.sh compiles it without UnRAR's header
    _link(ws, tree, objects, out, port={"/dialogs": dialogs, "/libraries": libraries})
