"""Turn private commits into public ones, and rebuild the full tree from them."""

import difflib
import io
import shutil
import subprocess
import tarfile
import tempfile
from pathlib import Path, PurePosixPath

from modtools.inputs import BASE_MANIFEST, check_tree, read_manifest
from modtools.leakcheck import (
    Originals,
    lines_with,
    next_identity,
    private_words,
    public_files,
)
from modtools.patchfmt import PatchError, apply_patch, make_patch, patch_path

EXPORTED = "refs/mod/exported"
DELETED = "patches/DELETED"
MOVED = "lists/moved.txt"
GENERATED = ("patches", "src")


class ExportError(Exception):
    """An export or apply was refused. Nothing was changed."""


def _git(repo: Path, *args: str) -> bytes:
    done = subprocess.run(["git", "-C", str(repo), *args], capture_output=True)
    if done.returncode:
        message = done.stderr.decode(errors="replace").strip()
        raise ExportError(f"git {args[0]} failed in {repo.name}: {message}")
    return done.stdout


def _write(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def _snapshot(repo: Path, commit: str) -> dict[str, bytes]:
    files = {}
    with tarfile.open(fileobj=io.BytesIO(_git(repo, "archive", commit))) as archive:
        for member in archive:
            if member.isfile():
                files[member.name] = archive.extractfile(member).read()
            elif not member.isdir():
                raise ExportError(f"{member.name}: only regular files can be exported")
    return files


def _branch(repo: Path) -> str:
    return _git(repo, "symbolic-ref", "--short", "HEAD").decode().strip()


def _exported(branch: str) -> str:
    """The name of the mark on the last exported commit. Every branch has its own."""
    return EXPORTED if branch == "master" else f"{EXPORTED}-{branch.replace('/', '-')}"


def _pending(private: Path) -> tuple[str, list[str]]:
    branch = _branch(private)
    roots = _git(private, "rev-list", "--max-parents=0", branch).decode().split()
    if len(roots) != 1:
        raise ExportError("the private repository must have exactly one root commit")
    start = roots[0]
    for mark in (_exported(branch), EXPORTED):  # a new branch goes on where master was
        known = _git(private, "for-each-ref", "--format=%(objectname)", mark).decode().strip()
        if known:
            start = known
            break
    if _git(private, "merge-base", start, branch).decode().strip() != start:
        raise ExportError("private history was rewritten after the last export")
    if _git(private, "rev-list", "--min-parents=2", f"{start}..{branch}").strip():
        raise ExportError("the private history contains a merge commit")
    commits = _git(private, "rev-list", "--reverse", f"{start}..{branch}").decode().split()
    return roots[0], commits


def waiting(private: Path, public: Path) -> list[str]:
    """Private commits that are not public yet."""
    if _branch(private) != _branch(public):
        raise ExportError("the two repositories are on different branches")
    return _pending(private)[1]


def mark_exported(private: Path) -> None:
    """The last private commit is public, whichever side it came from."""
    _git(private, "update-ref", _exported(_branch(private)), "HEAD")


def _moved(public: Path, known) -> dict[str, list[str]]:
    """For each file with moved text, the other original files it may copy from."""
    path = public / MOVED
    found = {}
    for number, line in enumerate(path.read_text().splitlines() if path.is_file() else [], 1):
        if not line.strip() or line.startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) != 2 or not fields[0] or fields[1] not in known:
            raise ExportError(f"{path.name}:{number}: expected a file and an original file")
        found.setdefault(fields[0], []).append(fields[1])
    return found


def _public_files(
    base: dict[str, bytes], tree: dict[str, bytes], moved: dict[str, list[str]]
) -> dict[str, bytes]:
    out = {}
    for name, data in tree.items():
        if name not in base and name not in moved:
            out[f"src/{name}"] = data
        elif data != base.get(name):
            others = {source: base[source] for source in moved.get(name, ())}
            out[f"patches/{name}.patch"] = make_patch(name, base.get(name, b""), data, others)
    deleted = sorted(set(base) - set(tree))
    if deleted:
        out[DELETED] = "".join(f"{name}\n" for name in deleted).encode()
    return out


def public_files_of(tree: dict[str, bytes], public: Path, original: Path) -> dict[str, bytes]:
    """The patches and new files for a source tree, without any private history."""
    manifest = read_manifest(public / BASE_MANIFEST)
    check_tree(original, manifest)
    base = {name: (original / name).read_bytes() for name in manifest}
    return _public_files(base, tree, _moved(public, manifest))


def replace_public(public: Path, files: dict[str, bytes]) -> None:
    """Make patches/ and src/ hold exactly these files."""
    with tempfile.TemporaryDirectory(dir=public) as scratch:
        for name, data in files.items():
            _write(Path(scratch) / name, data)
        for top in GENERATED:
            shutil.rmtree(public / top, ignore_errors=True)
            if (Path(scratch) / top).exists():
                (Path(scratch) / top).rename(public / top)


def _base(private: Path, root: str, public: Path, original: Path) -> dict[str, bytes]:
    """The original files that the patches apply to. The private root commit has some of them."""
    manifest = read_manifest(public / BASE_MANIFEST)
    check_tree(original, manifest)
    base = {name: (original / name).read_bytes() for name in manifest}
    for name, data in _snapshot(private, root).items():
        if base.get(name) != data:
            raise ExportError(f"private root commit: {name} is not an original file")
    return base


def export_commits(
    private: Path, public: Path, original: Path, others: dict[str, bytes] | None = None
) -> list[str]:
    if _git(public, "status", "--porcelain").strip():
        raise ExportError("the public repository has uncommitted changes")
    if _branch(private) != _branch(public):
        raise ExportError(
            f"the private repository is on {_branch(private)}, the public one on {_branch(public)}"
        )
    root, commits = _pending(private)
    if not commits:
        return []
    base = _base(private, root, public, original)
    moved = _moved(public, base)
    originals = Originals(original, public / "leak-exceptions.txt", others)

    with tempfile.TemporaryDirectory() as scratch:
        words = private_words()
        if lines_with(next_identity(public), words):
            raise ExportError("the public repository's Git identity holds a private word")
        builds = []
        for commit in commits:
            build = Path(scratch) / commit
            build.mkdir()
            for name, data in _public_files(base, _snapshot(private, commit), moved).items():
                _write(build / name, data)
            published = [(name, (build / name).read_bytes()) for name in public_files(build)]
            published.append(("message", _message(private, commit)))
            for name, data in published:
                for leak in originals.leaks(name, data):
                    raise ExportError(
                        f"{commit[:10]} would publish original text: {name}:{leak.line}"
                        f" ({leak.length} lines from {leak.original_file})"
                    )
                if lines_with(name.encode(), words):
                    raise ExportError(f"{commit[:10]} has a private word in a path: {name}")
                for line in lines_with(data, words):
                    raise ExportError(f"{commit[:10]} would publish a private word: {name}:{line}")
            builds.append((commit, build))
        return [_publish(private, public, commit, build) for commit, build in builds]


def _message(private: Path, commit: str) -> bytes:
    return _git(private, "log", "-1", "--format=%B", commit)


def _publish(private: Path, public: Path, commit: str, build: Path) -> str:
    message = _message(private, commit).decode().strip()
    try:
        for top in GENERATED:
            shutil.rmtree(public / top, ignore_errors=True)
            if (build / top).exists():
                shutil.copytree(build / top, public / top)
        tops = [
            top
            for top in GENERATED
            if (public / top).exists() or _git(public, "ls-files", top).strip()
        ]
        if tops:
            _git(public, "add", "-A", "-f", "--", *tops)
        _git(public, "commit", "-q", "--allow-empty", "-m", message)
    except BaseException:
        _git(public, "reset", "-q", "--", ".")
        for top in GENERATED:
            shutil.rmtree(public / top, ignore_errors=True)
            if _git(public, "ls-files", top).strip():
                _git(public, "checkout", "-q", "--", top)
        raise
    _git(private, "update-ref", _exported(_branch(private)), commit)
    return _git(public, "rev-parse", "HEAD").decode().strip()


def _safe(name: str) -> str:
    path = PurePosixPath(name)
    if path.is_absolute() or ".." in path.parts or "\\" in name or ":" in name:
        raise ExportError(f"{name}: path leaves the output directory")
    return name


def _patches(public: Path) -> dict[str, bytes]:
    found = {}
    for path in sorted((public / "patches").rglob("*.patch")):
        data = path.read_bytes()
        name = _safe(patch_path(data))
        expected = path.relative_to(public / "patches").as_posix().removesuffix(".patch")
        if name != expected:
            raise ExportError(f"{expected}.patch: patches {name} instead")
        found[name] = data
    return found


def apply_tree(cd: Path, public: Path, out: Path) -> None:
    if out.exists():
        raise ExportError(f"{out} already exists")
    for path in (p for top in GENERATED for p in (public / top, *(public / top).rglob("*"))):
        if path.is_symlink():  # it could bring in any file of this computer
            raise ExportError(f"{path.relative_to(public)}: is a link to another file")
    manifest = read_manifest(public / BASE_MANIFEST)
    check_tree(cd, manifest)
    patches = _patches(public)
    listing = public / DELETED
    deleted = set(listing.read_text().splitlines()) if listing.is_file() else set()
    moved = _moved(public, manifest)
    unknown = deleted - set(manifest) or set(patches) - set(manifest) - set(moved)
    if unknown:
        raise ExportError(f"{min(unknown)}: not an original file")

    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as scratch:
        tree = Path(scratch) / "tree"
        tree.mkdir()
        base = {name: (cd / name).read_bytes() for name in manifest}
        for name in sorted((set(base) | set(patches)) - deleted):
            data = base.get(name, b"")
            try:
                _write(
                    tree / name,
                    apply_patch(patches[name], data, base) if name in patches else data,
                )
            except PatchError as error:
                raise ExportError(str(error)) from error
        for path in sorted((public / "src").rglob("*")):
            if path.is_file():
                name = path.relative_to(public / "src").as_posix()
                if (tree / name).exists():
                    raise ExportError(f"src/{name}: would replace an original file")
                _write(tree / name, path.read_bytes())
        tree.rename(out)


def show_diff(cd: Path, public: Path, path: str) -> str:
    base = {name: (cd / name).read_bytes() for name in read_manifest(public / BASE_MANIFEST)}
    old = base.get(path, b"")
    new = apply_patch((public / "patches" / f"{path}.patch").read_bytes(), old, base)
    return "".join(
        line.rstrip("\r\n") + "\n"
        for line in difflib.unified_diff(
            old.decode("latin-1").split("\n"),
            new.decode("latin-1").split("\n"),
            f"a/{path}",
            f"b/{path}",
            lineterm="",
        )
    )
