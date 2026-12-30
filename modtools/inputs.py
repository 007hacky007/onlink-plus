"""Locate, extract and verify the original files everything is built from."""

import hashlib
from pathlib import Path

PINNED = {
    "inputs/onlink/onlink": "0b06f4c089342f3560229cd20ada0cd8730bd29566fcc6fee87b0ab053934611",
    "inputs/onlink/data.dat": "4bd0c513e0c435ab88bc448c06d51ae034fcb6575ab4d10c2b22920625aa20ec",
}
BASE = "inputs/uplink155"  # Uplink 1.55, what the patches apply to
BASE_MANIFEST = "manifests/uplink-1.55.sha256"
GAME_TREES = ("lib", "uplink/src")
# With the parts of contrib that are Uplink's own or come without a licence.
BASE_TREES = (*GAME_TREES, "contrib/irclib", "contrib/unrar/unrar.cpp", "contrib/unrar/unrar.h")
# Only to recognise text that is not ours to publish: tree and list of files.
OTHERS = {
    "1.55": ("inputs/uplink155", "manifests/uplink-1.55-rest.sha256"),
    "1.31": ("inputs/cd", "manifests/devcd-1.31.sha256"),
    "1.31 rest": ("inputs/cd", "manifests/devcd-1.31-rest.sha256"),
    "stormchild": ("inputs/stormchild", "manifests/stormchild.sha256"),
}
LIBRARIES = ("inputs/lib", "manifests/libraries.sha256")  # archives of lists/libraries.md


class InputError(Exception):
    """An input file is missing or is not the expected version."""


def public_root() -> Path:
    return Path(__file__).resolve().parent.parent


def one_folder() -> bool:
    """Whether everything lies in work/ of this repository, as `./dev setup` makes it.

    The other way is a folder with this repository as public/ beside inputs/ and private/."""
    return public_root().name != "public"


def workspace() -> Path:
    return public_root() / "work" if one_folder() else public_root().parent


def manifest_path() -> Path:
    return public_root() / BASE_MANIFEST


def sha256_file(path: Path) -> str:
    with open(path, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def tree_files(tree: Path, tops: tuple[str, ...] = BASE_TREES) -> list[str]:
    """Posix paths of every game source file, sorted. Bundled libraries are left out."""
    return sorted(
        p.relative_to(tree).as_posix()
        for top in tops
        for p in (tree / top, *(tree / top).rglob("*"))
        if p.is_file()
    )


def rest_files(tree: Path) -> list[str]:
    """Text files outside the game and the libraries of other people, sorted."""
    found = []
    for path in tree.rglob("*"):
        name = path.relative_to(tree).as_posix()
        if name.startswith((*(f"{top}/" for top in BASE_TREES), "source/", ".git/")):
            continue
        if name in BASE_TREES or name.startswith("contrib/") and name != "contrib/unrar/unrar.dev":
            continue
        if path.is_file() and b"\0" not in path.read_bytes():
            found.append(name)
    return sorted(found)


def write_manifest(tree: Path, out: Path, names: list[str] | None = None) -> None:
    names = tree_files(tree) if names is None else names
    lines = [f"{sha256_file(tree / name)}  {name}\n" for name in names]
    out.write_text("".join(lines), encoding="utf-8")


def read_manifest(path: Path) -> dict[str, str]:
    result = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        digest, name = line.split("  ", 1)
        result[name] = digest
    return result


def check_tree(tree: Path, manifest: dict[str, str]) -> None:
    """Raise InputError naming the first file that is missing or differs."""
    for name, digest in manifest.items():
        path = tree / name
        if not path.is_file():
            raise InputError(f"{name}: missing from {tree}")
        if sha256_file(path) != digest:
            raise InputError(f"{name}: not the expected version")


def other_texts(ws: Path, root: Path) -> dict[str, bytes]:
    """Every file of the other sources, checked, under "source:path".

    Only the maintainers have all of them. In one folder those that are missing are left out."""
    found = {}
    for label, (tree, manifest) in OTHERS.items():
        names = read_manifest(root / manifest)
        if one_folder() and not all((ws / tree / name).is_file() for name in names):
            continue
        check_tree(ws / tree, names)
        found |= {f"{label}:{name}": (ws / tree / name).read_bytes() for name in names}
    return found


def verify_inputs(ws: Path) -> None:
    for name, digest in PINNED.items():
        path = ws / name
        if not path.is_file():
            raise InputError(f"{name}: missing")
        if sha256_file(path) != digest:
            raise InputError(f"{name}: unexpected contents")
    check_tree(ws / BASE, read_manifest(public_root() / BASE_MANIFEST))
    for tree, manifest in (*OTHERS.values(), LIBRARIES):
        if (ws / tree).exists():  # not every command needs them
            check_tree(ws / tree, read_manifest(public_root() / manifest))
