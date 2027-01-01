"""Compile a whole source tree, and reuse every object that is still valid."""

import hashlib
import json
import os
import posixpath
import tempfile
import time
from pathlib import Path

from modtools.build import Job, compile_batch, image_id
from modtools.inputs import BASE, GAME_TREES, InputError, public_root

FLAGS = (
    *("-O2", "-fno-strict-aliasing", "-fpermissive", "-w", "-D_REENTRANT"),
    *("-DUSE_FAST_ASSERT", "-DFULLGAME", "-DUSE_SDL", "-DUSE_FTGL"),
)
PORT = "MOD_PORT"  # what only a build for players has, see port/
# Asserts in CrissCross name this path, so the files must appear there.
CRISSCROSS = "contrib/install/include"
C55, LIB = f"{BASE}/contrib", "inputs/lib"
# The parts of contrib that the game's tree has itself, and the libraries from outside. A named
# one is found as <FTGL/...>, <unrar/...>.
OWN = ("contrib/irclib", "contrib/irclib/linux", "contrib/unrar", "contrib/terra/src")
NEW = {
    "tcp4u": f"{C55}/tcp4u.331/Include",
    "freetype": f"{LIB}/freetype-2.5.0.1/freetype-2.5.0.1/include",
}
NEW_NAMED = {
    "FTGL": f"{LIB}/ftgl-2.1.3-rc5/ftgl-2.1.3~rc5/src/FTGL",
    "unrar": f"{LIB}/unrarsrc-4.2.4/unrar",
}
GAME = "uplink/src"
KEPT = 6  # builds remembered per file, so that switching between trees stays fast


def _digest(*parts: str) -> str:
    return hashlib.sha256("\0".join(parts).encode()).hexdigest()


def sources(tree: Path, excluded: Path) -> list[str]:
    """Every .cpp file of the game that is not listed as excluded."""
    left_out = set()
    for number, line in enumerate(excluded.read_text(encoding="utf-8").splitlines(), 1):
        if not line or line.startswith("#"):
            continue
        name, _, reason = line.partition("\t")
        if not reason.strip():
            raise InputError(f"{excluded.name}:{number}: expected a file, a tab and a reason")
        left_out.add(name)
    found = (p.relative_to(tree).as_posix() for t in GAME_TREES for p in (tree / t).rglob("*.cpp"))
    return sorted(set(found) - left_out)


class Cache:
    def __init__(self, directory: Path, image: str | None = None):
        self.directory = directory
        self.image = image or image_id()

    def build(
        self,
        tree: Path,
        names: list[str],
        flags: tuple[str, ...],
        includes: list[str],
        mounts: dict[str, Path],
        compiler: str | None = None,
    ) -> tuple[dict[str, Path], dict[str, str]]:
        """Object files by source, and the compiler's messages for failed sources.

        In an include, {root} stands for the way from the compiler's directory to
        the top of the tree. That is uplink/src for the game, and the top itself for
        the libraries. A library from outside names its compiler, which runs at the top.
        """
        self.directory.mkdir(parents=True, exist_ok=True)
        places = {"/tree": tree, **mounts}
        hashes: dict[str, str] = {}

        def content(inside: str) -> str:
            """Hash of a file as the container sees it. Its own files never change."""
            if inside not in hashes:
                hashes[inside] = "system"
                for place in sorted(places, key=len, reverse=True):
                    if inside.startswith(place + "/"):
                        path = places[place] / inside[len(place) + 1 :]
                        exists = path.is_file()
                        hashes[inside] = (
                            hashlib.sha256(path.read_bytes()).hexdigest() if exists else "missing"
                        )
                        break
            return hashes[inside]

        def changed(inside: str, since: float) -> bool:
            """Nobody knows then whether the object has the old or the new text."""
            for place in sorted(places, key=len, reverse=True):
                if inside.startswith(place + "/"):
                    path = places[place] / inside[len(place) + 1 :]
                    return path.is_file() and path.stat().st_mtime >= since
            return False

        # A new header can hide one of the same name, so the list of names counts.
        headers = [
            f"{place}/{p.relative_to(root).as_posix()}"
            for place, root in sorted(places.items())
            for p in sorted(root.rglob("*.h"))
            if ".git" not in p.parts
        ]
        base = _digest(self.image, *flags, *includes, *headers, *([compiler] if compiler else []))

        objects, missing = {}, []
        for name in names:
            for build in self._builds(name, base):
                path = self.directory / build["object"]
                if path.exists() and all(content(f) == h for f, h in build["files"].items()):
                    try:
                        self._used(path, self._index(name, base))
                    except FileNotFoundError:  # another build has just cleaned up
                        continue
                    objects[name] = path
                    break
            else:
                missing.append(name)

        errors = {}
        with tempfile.TemporaryDirectory(dir=self.directory) as scratch:
            jobs = []
            for n, name in enumerate(missing):
                top = GAME if name.startswith(GAME + "/") else ""
                root = "../../" if top else ""
                found = tuple(f"-I{i.replace('{root}', root)}" for i in includes)
                source = name.removeprefix(GAME + "/")
                out = Path(scratch) / f"{n}.o"
                jobs.append(Job(source, (*flags, *found), out, top, compiler or "g++-7"))
            begun = time.time()
            results = compile_batch(tree, jobs, [], mounts) if jobs else []
            for name, job, error in zip(missing, jobs, results):
                if error:
                    errors[name] = error
                    continue
                used = _used_files(job.out.with_suffix(".d").read_text(), f"/tree/{job.directory}")
                if late := [f for f in used if changed(f, begun)]:
                    errors[name] = f"error: {late[0]} changed while it was compiled, build again\n"
                    continue
                files = {f: content(f) for f in used}
                stored = _digest(base, name, json.dumps(files, sort_keys=True)) + ".o"
                job.out.rename(self.directory / stored)
                objects[name] = self.directory / stored
                self._remember(name, base, {"object": stored, "files": files})
        return dict(sorted(objects.items())), errors

    def _used(self, *paths: Path) -> None:
        """Note the time of use, and leave the time of the build as it is."""
        for path in paths:
            os.utime(path, ns=(time.time_ns(), path.stat().st_mtime_ns))

    def prune(self, days: int = 3) -> None:
        """Delete objects and their indexes that nothing used for some days."""
        limit = time.time() - days * 24 * 3600
        for entry in os.scandir(self.directory):
            if entry.is_file() and entry.name.endswith((".o", ".json")):
                try:
                    times = entry.stat()
                except FileNotFoundError:  # another build does the same
                    continue
                if max(times.st_atime, times.st_mtime) < limit:
                    Path(entry.path).unlink(missing_ok=True)

    def _index(self, name: str, base: str) -> Path:
        return self.directory / f"{_digest(name, base)[:32]}.json"

    def _builds(self, name: str, base: str) -> list[dict]:
        path = self._index(name, base)
        return json.loads(path.read_text()) if path.exists() else []

    def _remember(self, name: str, base: str, build: dict) -> None:
        builds = [build, *self._builds(name, base)][:KEPT]
        self._index(name, base).write_text(json.dumps(builds))


def _used_files(rule: str, directory: str) -> list[str]:
    """Absolute container paths from a make rule written by the compiler."""
    text = rule.replace("\\\n", " ").split(":", 1)[1].replace("\\ ", "\0")
    names = (name.replace("\0", " ") for name in text.split())
    return sorted({posixpath.normpath(posixpath.join(directory, name)) for name in names})


def _with_switch(tree: Path, names: list[str], switch: str) -> list[str]:
    """The sources that ask for this. A header must not, because only these are compiled again."""
    for path in sorted(p for top in GAME_TREES for p in (tree / top).rglob("*.h")):
        if switch.encode() in path.read_bytes():
            raise InputError(f"{path.relative_to(tree)}: {switch} cannot stand in a header")
    return [name for name in names if switch.encode() in (tree / name).read_bytes()]


def compile_tree(ws: Path, tree: Path, extra: tuple[str, ...] = (), port: bool = False) -> tuple[dict, dict]:
    """Compile the game. Returns objects and errors by source.

    With port, the game looks for Uplink before it starts.
    """
    names = sources(tree, public_root() / "lists/not-compiled.txt")
    changed = _with_switch(tree, names, PORT) if port else []
    libraries = [p.name for p in sorted((tree / "lib").iterdir()) if p.is_dir()]
    includes = [".", f"{{root}}{GAME}", *(f"{{root}}lib/{name}" for name in libraries), "/shims", f"{{root}}{CRISSCROSS}"]
    includes += [f"{{root}}{name}" for name in OWN] + [f"/contrib/{name}" for name in NEW]
    includes += ["/named", "/usr/include/SDL"]
    mounts = {
        "/shims": public_root() / "container/shims",
        f"/tree/{CRISSCROSS}": ws / "inputs/crisscross/source",
        **{f"/contrib/{name}": ws / place for name, place in NEW.items()},
        **{f"/named/{name}": ws / place for name, place in NEW_NAMED.items()},
    }
    cache = Cache(ws / "private/analysis/objects")
    objects, errors = cache.build(tree, names, FLAGS + extra, includes, mounts)
    if changed:
        again, failed = cache.build(tree, changed, (*FLAGS, *extra, f"-D{PORT}"), includes, mounts)
        objects, errors = objects | again, errors | failed
    cache.prune()
    return objects, errors
