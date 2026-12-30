"""What `./dev` does: get the source, build the game, play it, keep changes as patches."""

import argparse
import os
import platform
import plistlib
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from modtools import build as compiler
from modtools import download, export, inputs, leakcheck, port
from modtools.build import BuildError
from modtools.inputs import InputError

# Uplink 1.55, a copy that other people keep on GitHub. Only the source is fetched, none of
# the game's pictures, sounds and texts.
SOURCE = "https://github.com/vb6mmorpg/uplink-source-code.git"
SOURCE_COMMIT = "013337cefbe4b69c1f75bf4289608875ee2ed404"
SOURCE_PARTS = ("/lib/", "/uplink/src/", "/contrib/irclib/", "/contrib/unrar/", "/contrib/tcp4u.331/", "/docs/")
CRISSCROSS = "https://github.com/tycho/crisscross.git"
CRISSCROSS_COMMIT = "0344bb49e1cfbff7b71fb42c09e4d0c961fefffe"
LIBRARIES = {
    "zlib-1.2.8.tar.gz": (
        "https://www.zlib.net/fossils/zlib-1.2.8.tar.gz",
        "https://downloads.sourceforge.net/project/libpng/zlib/1.2.8/zlib-1.2.8.tar.gz",
    ),
    "freetype-2.5.0.1.tar.gz": (
        "https://download.savannah.gnu.org/releases/freetype/freetype-old/freetype-2.5.0.1.tar.gz",
        "https://downloads.sourceforge.net/project/freetype/freetype2/2.5.0/freetype-2.5.0.1.tar.gz",
    ),
    "ftgl-2.1.3-rc5.tar.gz": ("http://archive.ubuntu.com/ubuntu/pool/universe/f/ftgl/ftgl_2.1.3~rc5.orig.tar.gz",),
    "unrarsrc-4.2.4.tar.gz": ("https://www.rarlab.com/rar/unrarsrc-4.2.4.tar.gz",),
}
HERE = {"Darwin": "mac", "Linux": "linux", "Windows": "windows"}
NOBODY = ("-c", "user.name=dev", "-c", "user.email=dev@localhost", "-c", "commit.gpgsign=false")


def say(text: str) -> None:
    print(text, flush=True)


def git(folder: Path, *args: str) -> str:
    done = subprocess.run(["git", "-C", str(folder), *args], capture_output=True, text=True)
    if done.returncode:
        raise InputError(f"git {args[0]}: {done.stderr.strip()}")
    return done.stdout


def checkout(address: str, commit: str, target: Path, parts: tuple[str, ...] = ()) -> None:
    """One commit of a repository, or only some folders of it."""
    if target.exists():
        return
    say(f"Getting {address}")
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as scratch:
        folder = Path(scratch) / "tree"
        subprocess.run(["git", "init", "-q", str(folder)], check=True)
        git(folder, "config", "core.autocrlf", "false")
        git(folder, "remote", "add", "origin", address)
        if parts:
            git(folder, "sparse-checkout", "set", "--no-cone", *parts)
        git(folder, "fetch", "-q", "--depth", "1", "--filter=blob:none", "origin", commit)
        git(folder, "-c", "advice.detachedHead=false", "checkout", "-q", commit)
        folder.rename(target)


def libraries(folder: Path) -> None:
    """The libraries inside the game, unpacked beside their archives."""
    folder.mkdir(parents=True, exist_ok=True)
    known = inputs.read_manifest(inputs.public_root() / inputs.LIBRARIES[1])
    for name, addresses in LIBRARIES.items():
        target = folder / name.removesuffix(".tar.gz")
        if target.is_dir():
            continue
        say(f"Getting {addresses[0]}")
        with tempfile.TemporaryDirectory(dir=folder) as scratch:
            file = Path(scratch) / name
            download.fetch(addresses, known[name], file)
            shutil.unpack_archive(file, Path(scratch) / "unpacked", filter="data")
            file.rename(folder / name)
            download.move(Path(scratch) / "unpacked", target)


class Folder:
    """Where things are."""

    def __init__(self) -> None:
        self.root = inputs.public_root()
        self.ws = inputs.workspace()
        self.original = self.ws / inputs.BASE
        self.game = self.ws / "private/uplink"

    def ready(self) -> None:
        if not self.game.is_dir():
            setup(self)


def _commit(game: Path, message: str) -> None:
    git(game, "add", "-A", "-f")
    who = NOBODY if inputs.one_folder() else ()
    git(game, *who, "commit", "-q", "--allow-empty", "-m", message)


def _two_repositories(at: Folder) -> None:
    """With a private history of its own, both sides have to be on the same branch and level."""
    if not inputs.one_folder() and export.waiting(at.game, at.root):
        raise InputError("the private repository has commits that are not exported yet")


def _hook(root: Path) -> None:
    """The check for text of Uplink runs before each commit.

    It is a copy, so that nobody's branch can bring other hooks when it is checked out."""
    target = root / git(root, "rev-parse", "--git-path", "hooks/pre-commit").strip()
    if target.exists() or not (root / "hooks/pre-commit").is_file():
        return
    own = (root / git(root, "rev-parse", "--git-common-dir").strip()).resolve()
    if not target.resolve().is_relative_to(own):  # one folder of hooks for all projects
        return say("Your git keeps its hooks elsewhere, so add hooks/pre-commit there if you like")
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(root / "hooks/pre-commit", target)
    target.chmod(0o755)
    say("Git now checks before each commit that no text of Uplink is in it")


def setup(at: Folder, source: str = SOURCE) -> None:
    """Everything that a build needs. What is there already stays."""
    checkout(source, SOURCE_COMMIT, at.original, SOURCE_PARTS)
    checkout(CRISSCROSS, CRISSCROSS_COMMIT, at.ws / "inputs/crisscross")
    libraries(at.ws / "inputs/lib")
    if not at.game.exists():
        say("Putting the source of the game together")
        export.apply_tree(at.original, at.root, at.game)
        git(at.game.parent, "init", "-q", at.game.name)
        git(at.game, "config", "core.autocrlf", "false")
        _commit(at.game, f"{port.NAME} as published")
    link = at.root / "game"
    if inputs.one_folder() and not link.exists():
        try:
            link.symlink_to(at.game.relative_to(at.root), target_is_directory=True)
        except OSError:  # Windows allows this only to some users
            say(f"The source is in {at.game}")
    if inputs.one_folder() and (at.root / ".git").exists():
        _hook(at.root)
    say("Ready. The source of the game is in game/")


def _changed(at: Folder) -> list[str]:
    return git(at.game, "status", "--porcelain", "-uall").splitlines()


def update(at: Folder) -> None:
    """After `git pull`: bring the new patches into the source of the game."""
    if not at.game.is_dir():
        return setup(at)
    if _changed(at):
        raise InputError("game/ has changes that are not saved. Run ./dev save or undo them first")
    _two_repositories(at)
    with tempfile.TemporaryDirectory(dir=at.ws) as scratch:
        fresh = Path(scratch) / "tree"
        export.apply_tree(at.original, at.root, fresh)
        _copy(fresh, at.game)
    changed = len(_changed(at))
    if changed:
        _commit(at.game, "Update")
        export.mark_exported(at.game)
    say(f"{changed} files of the game changed" if changed else "The source of the game is up to date")


def _copy(fresh: Path, game: Path) -> None:
    """Make game equal to fresh. Equal files keep their date, so a build is short."""
    new = {p.relative_to(fresh).as_posix() for p in fresh.rglob("*") if p.is_file()}
    old = {n for n in git(game, "ls-files", "-z").split("\0") if n}
    for name in sorted(new):
        data = (fresh / name).read_bytes()
        if not (game / name).is_file() or (game / name).read_bytes() != data:
            (game / name).parent.mkdir(parents=True, exist_ok=True)
            (game / name).write_bytes(data)
    for name in sorted(old - new):
        (game / name).unlink(missing_ok=True)


def save(at: Folder) -> None:
    """Write what changed in game/ into patches/ and src/, which is what a pull request has."""
    if not at.game.is_dir():
        raise InputError("there is no game/ yet, run ./dev setup")
    _two_repositories(at)
    others = inputs.other_texts(at.ws, at.root)
    originals = leakcheck.Originals(at.original, at.root / "leak-exceptions.txt", others)
    names = [n for n in git(at.game, "ls-files", "-z", "-co", "--exclude-standard").split("\0") if n]
    for name in names:
        if (at.game / name).is_symlink():
            raise InputError(f"{name}: a link to another file cannot be published")
    tree = {name: (at.game / name).read_bytes() for name in names if (at.game / name).is_file()}
    files = export.public_files_of(tree, at.root, at.original)
    words = leakcheck.private_words()
    for name, data in files.items():
        for leak in originals.leaks(name, data):
            raise InputError(
                f"{name}, line {leak.line}: {leak.length} lines are also in the original {leak.original_file}."
                " Text of Uplink cannot be published. If you moved code to another file, name both in lists/moved.txt"
            )
        for line in leakcheck.lines_with(data, words):
            raise InputError(f"{name}, line {line}: names a folder or a person of this computer")
    export.replace_public(at.root, files)
    if _changed(at):
        _commit(at.game, "Saved")
        export.mark_exported(at.game)
    shown = git(at.root, "status", "--short", "--", *export.GENERATED).rstrip()
    say(shown or "Nothing changed")
    if shown:
        say("\nThese files are your change. Now: git add patches src && git commit")


def _image() -> None:
    """The container that compiles the Linux version, built once."""
    if not shutil.which("docker"):
        raise BuildError("the Linux version is compiled in a container, please install Docker")
    try:
        compiler.image_id()
    except BuildError:
        say("Building the container for the compiler, once. This takes some minutes")
        place = inputs.public_root() / "container"
        command = ["docker", "build", "--platform", "linux/amd64", "-t", compiler.IMAGE, str(place)]
        if subprocess.run(command).returncode:
            raise BuildError("the container could not be built")


def build(at: Folder, system: str | None = None, every_mac: bool = False) -> Path:
    """The version for players, in work/play."""
    system = system or HERE.get(platform.system(), "")
    if system == "mac" and platform.system() != "Darwin":
        raise BuildError("the Mac version can only be built on a Mac")
    if system == "mac" and subprocess.run(["xcode-select", "-p"], capture_output=True).returncode:
        raise BuildError("Apple's compiler is missing. Install it with: xcode-select --install")
    if system == "windows" and not shutil.which("x86_64-w64-mingw32-g++"):
        raise BuildError("MinGW-w64 is missing. Mac: brew install mingw-w64, Ubuntu: sudo apt install mingw-w64")
    at.ready()
    if system == "linux":
        _image()
    out = at.ws / "play" / system
    out.parent.mkdir(parents=True, exist_ok=True)
    say(f"Building {port.NAME} for {system}. The first time takes some minutes")
    with tempfile.TemporaryDirectory(dir=out.parent) as scratch:
        done = port.build(at.ws, at.game, system, Path(scratch) / "new", every_mac)
        if out.exists():
            out.rename(Path(scratch) / "old")
        done.rename(out)
    say(f"Done: {out}")
    return out


def pack(at: Folder, system: str | None = None) -> Path:
    """An archive of one version, for a release. That of the Mac is for Apple and Intel."""
    out = build(at, system, every_mac=(system or HERE.get(platform.system())) == "mac")
    system = out.name
    name = port.NAME.lower().replace(" ", "-")
    archive = out.parent / f"{name}-{system}{'.tar.gz' if system == 'linux' else '.zip'}"
    archive.unlink(missing_ok=True)
    port.pack(out, system, archive)
    say(f"Packed: {archive}")
    return archive


def install(at: Folder, applications: Path | None = None) -> Path:
    """Build the Mac version on this Mac and put it beside the other programs."""
    if platform.system() != "Darwin":
        raise BuildError("install is for the Mac. Elsewhere, ./dev build puts the game into work/play")
    if not applications:
        applications = Path("/Applications")
        if not os.access(applications, os.W_OK):
            applications = Path.home() / "Applications"
    name = f"{port.NAME}.app"
    target, info = applications / name, "Contents/Info.plist"
    source = build(at) / name
    if target.exists():
        ours = plistlib.loads((source / info).read_bytes())["CFBundleIdentifier"]
        try:
            theirs = plistlib.loads((target / info).read_bytes()).get("CFBundleIdentifier")
        except (OSError, ValueError):
            theirs = None
        if theirs != ours:
            raise BuildError(f"{target} is another program, so it stays as it is")
    applications.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=applications) as scratch:
        shutil.copytree(source, Path(scratch) / "new", symlinks=True)
        if target.exists():
            target.rename(Path(scratch) / "old")
        (Path(scratch) / "new").rename(target)
    say(f"Installed: {target}")
    return target


def play(at: Folder, options: list[str]) -> int:
    """Build when something changed, then start. Uplink has to be installed."""
    system = HERE.get(platform.system(), "")
    if system == "windows":
        raise BuildError("On Windows, start uplink-reconnected.exe of the package, or build it in WSL")
    out = build(at)
    program = (out / f"{port.NAME}.app/Contents/MacOS" if system == "mac" else out) / port.PROGRAMS[0]
    return subprocess.run([program, *options]).returncode


def test(at: Folder, options: list[str]) -> int:
    """The tests that need nothing but this repository, or those that are named."""
    chosen = options or ["-m", "not inputs and not container", "-n", "4", "-q"]
    return subprocess.run([sys.executable, "-m", "pytest", *chosen], cwd=at.root).returncode


HELP = """./dev COMMAND

  play             build the game if needed and start it
  install          build the Mac version and put it into the applications
  setup [ADDRESS]  get the source of Uplink and everything else, into work/
  build [SYSTEM]   the version for players: mac, windows or linux
  pack [SYSTEM]    build and put it into an archive: mac, windows or linux
  save             turn your changes in game/ into patches for a pull request
  update           after git pull: bring game/ up to date
  test             run the tests that need no original files
"""


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="./dev", usage=HELP, add_help=False)
    parser.add_argument("command", nargs="?", choices=("play", "install", "setup", "build", "pack", "save", "update", "test"))
    args, rest = parser.parse_known_args(argv)
    at = Folder()
    try:
        match args.command:
            case "setup":
                setup(at, *rest[:1])
            case "build":
                build(at, rest[0] if rest else None)
            case "pack":
                pack(at, rest[0] if rest else None)
            case "save":
                save(at)
            case "update":
                update(at)
            case "install":
                install(at)
            case "play":
                return play(at, rest)
            case "test":
                return test(at, rest)
            case _:
                print(HELP, end="")
    except (InputError, BuildError, export.ExportError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
