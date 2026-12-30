"""Run our own build in a sealed container and keep its log and pictures of its screen."""

import os
import stat
import subprocess
import uuid
from dataclasses import dataclass
from pathlib import Path

from elftools.common.exceptions import ELFError
from elftools.elf.elffile import ELFFile

from modtools.build import BuildError
from modtools.inputs import PINNED, InputError, sha256_file

IMAGE = "onlink-run"
FOLDER = ".uplink-reconnected"  # of the game, in the home directory
MARKER = ".onlink-run"  # in every home directory that belongs to these runs
ORIGINAL = "inputs/onlink/onlink"
DATA = "inputs/onlink/data.dat"
GRACE = 60  # seconds for the container beside the program's own time
LONGEST = 16 * 1024 * 1024  # bytes read of any text the program leaves


@dataclass(frozen=True)
class Outcome:
    exit_code: int | None  # None when the program still ran at the time limit
    log: str
    pictures: list[Path]


def _is_file(path: Path) -> bool:
    return path.exists(follow_symlinks=False) and stat.S_ISREG(path.lstat().st_mode)


def _read(directory: Path, *names: str) -> str | None:
    """A text the program left, or None. It could have left a link out of its directory."""
    flags = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK
    opened = [os.open(directory, os.O_RDONLY | os.O_DIRECTORY)]
    try:
        for name in names:
            opened.append(os.open(name, flags, dir_fd=opened[-1]))
        if not stat.S_ISREG(os.fstat(opened[-1]).st_mode):
            return None
        with open(opened.pop(), "rb") as f:
            return f.read(LONGEST).decode(errors="replace")
    except OSError:
        return None
    finally:
        for number in opened:
            os.close(number)


def _code(program: Path) -> list[bytes]:
    """The program's code in blocks of 4096 bytes. The headers survive a strip, sections do not."""
    with open(program, "rb") as f:
        try:
            segments = [s for s in ELFFile(f).iter_segments("PT_LOAD") if s["p_flags"] & 1]
            data = b"".join(segment.data() for segment in segments)
        except ELFError:
            return []
    return [data[i : i + 4096] for i in range(0, len(data) - 4095, 4096)]


def _is_original(ws: Path, program: Path) -> bool:
    """The original program, also when it was stripped or changed a little."""
    if sha256_file(program) == PINNED[ORIGINAL]:
        return True
    if not (ws / ORIGINAL).is_file():
        return False
    theirs, ours = {*_code(ws / ORIGINAL)}, _code(program)
    return sum(block in theirs for block in ours) * 2 > len(ours)


def _check(ws: Path, program: Path, out: Path, home: Path) -> None:
    if not program.is_file():
        raise InputError(f"{program}: not a file")
    if _is_original(ws, program):
        raise InputError(f"{program}: this is the original program, which is never run")
    if not (ws / DATA).is_file() or sha256_file(ws / DATA) != PINNED[DATA]:
        raise InputError(f"{ws / DATA}: this is not the data.dat for tests")
    for path in (out, home):
        if path.exists() and not path.is_dir():
            raise InputError(f"{path}: not a directory")
    if out.exists() and any(out.iterdir()):
        raise InputError(f"{out}: not empty, results are never mixed")
    if home.exists() and any(home.iterdir()) and not _is_file(home / MARKER):
        raise InputError(f"{home}: this home directory is not empty and not of an earlier run")
    if home.resolve() == out.resolve():
        raise InputError(f"{home}: the home directory has to be another one than the results")
    if home.resolve() in out.resolve().parents or out.resolve() in home.resolve().parents:
        raise InputError(f"{home}: the home directory and the results cannot be inside each other")


def container_command(program: Path, data: Path, out: Path, home: Path, seconds: int) -> list[str]:
    """Everything the program can reach is on this command line."""
    options = "--rm --pull never --platform linux/amd64 --network none --read-only --cap-drop ALL"
    options += " --security-opt no-new-privileges --user 1000:1000 --pids-limit 128 --memory 2g"
    options += " --tmpfs /tmp -e HOME=/home/player -e SDL_AUDIODRIVER=dummy"
    options += " -e LIBGL_ALWAYS_SOFTWARE=1"
    mounts = [f"{program}:/game/onlink:ro", f"{data}:/game/data.dat:ro"]
    mounts += [f"{out}:/out", f"{home}:/home/player"]
    volumes = [word for mount in mounts for word in ("-v", mount)]
    return ["docker", "run", *options.split(), *volumes, IMAGE, str(seconds)]


def run_program(ws: Path, program: Path, out: Path, home: Path, seconds: int = 60) -> Outcome:
    """Run the program, which must not be the original one, for a limited time."""
    _check(ws, program, out, home)
    out.mkdir(parents=True, exist_ok=True)
    home.mkdir(parents=True, exist_ok=True)
    (home / MARKER).touch()
    (out / "program.sha256").write_text(sha256_file(program) + "\n")

    paths = (program, ws / DATA, out, home)
    command = container_command(*(path.resolve() for path in paths), seconds)
    name = f"onlink-run-{uuid.uuid4().hex}"
    command[2:2] = ["--name", name]
    try:
        done = subprocess.run(command, capture_output=True, text=True, timeout=seconds + GRACE)
    except subprocess.TimeoutExpired:
        subprocess.run(["docker", "kill", name], capture_output=True)
        done = None
    if done and done.returncode:
        if "No such image" in done.stderr:
            raise BuildError(
                f"image {IMAGE} is missing, create it with:"
                f" docker build --platform linux/amd64 -t {IMAGE} container/run"
            )
        raise BuildError((done.stdout + done.stderr).strip())

    log = _read(home, FOLDER, "log")
    if log is not None:
        (out / "log").unlink(missing_ok=True)  # it could be a link of the program
        (out / "log").write_text(log)
    code = (_read(out, "exit-code") or "").strip()
    return Outcome(
        int(code) if code.isdecimal() else None,
        (log or "") + (_read(out, "output") or ""),
        [picture for picture in sorted(out.glob("picture-*.png")) if _is_file(picture)],
    )
