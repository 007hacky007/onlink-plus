"""Compile files with a fixed compiler, inside its container."""

import os
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass
from pathlib import Path

IMAGE = "uplink-mod-gcc"
# The date of version 1.0. GCC takes __DATE__ and __TIME__ from this, so equal sources give equal programs.
BUILT = 1798588800
PARALLEL = 6
# macOS allows 245760 open files in total and crashes when they run out. 8000 are normal.
MANY_FILES = 60000
TOO_MANY_FILES = 150000


class BuildError(Exception):
    """The container or the compiler failed. The message holds its output."""


@dataclass(frozen=True)
class Job:
    source: str
    flags: tuple[str, ...]
    out: Path  # the compiler's list of used headers goes beside it as .d
    directory: str = ""  # inside the tree, where the compiler runs
    compiler: str = "g++-7"


def _around(directory: Path, inner: list[str]) -> list[Path]:
    """The directory, or as much of it as possible without the inner paths."""
    if not inner:
        return [directory]
    found = []
    for path in sorted(directory.iterdir()):
        below = [name.partition("/")[2] for name in inner if name.split("/")[0] == path.name]
        if path.name != ".git" and "" not in below:
            found += _around(path, below)
    return found


def open_files() -> int:
    """How many files all programs on this Mac have open."""
    command = ["/usr/sbin/sysctl", "-n", "kern.num_files"]
    return int(subprocess.run(command, check=True, capture_output=True, text=True).stdout)


def release_files() -> None:
    """Let Docker Desktop close the files of earlier containers when too many are open.

    It keeps every file open that a container has read, also after the container is
    gone, until Linux forgets the file. Only a privileged container can ask for that.
    It gets no directories and no network, and runs at most once a minute. When that did
    not help, no more containers start.
    """
    if sys.platform != "darwin" or open_files() <= MANY_FILES:
        return
    last = Path(tempfile.gettempdir()) / "modtools-released-files"
    if not last.exists() or time.time() - last.stat().st_mtime >= 60:
        last.touch()
        subprocess.run(
            ["docker", "run", "--rm", "--pull", "never", "--platform", "linux/amd64"]
            + ["--network", "none", "--privileged", IMAGE]
            + ["sh", "-c", "echo 2 > /proc/sys/vm/drop_caches"],
            capture_output=True,
        )
    if (count := open_files()) > TOO_MANY_FILES:
        raise BuildError(
            f"{count} files are open on this Mac, it crashes at 245760. Restart Docker Desktop"
        )


def _user() -> list[str]:
    """On Linux the results would belong to root. Docker Desktop on a Mac sees to it itself."""
    return ["--user", f"{os.getuid()}:{os.getgid()}"] if sys.platform == "linux" else []


def run_in_container(
    tree: Path,
    command: list[str],
    mounts: dict[str, Path] | None = None,
    stdin: str = "",
    writable: Path | None = None,
) -> str:
    """Run a command with the tree read-only at /tree and no network.

    A mount can be inside the tree. It then takes the place of what the tree has
    there. Everything beside it is mounted one by one, because nothing can be
    created in a read-only tree.
    """
    release_files()
    inner = [name.removeprefix("/tree/") for name in mounts or {} if name.startswith("/tree/")]
    volumes = [
        f"{path}:/tree/{path.relative_to(tree.resolve()).as_posix()}:ro".replace(
            "/tree/.:", "/tree:"
        )
        for path in _around(tree.resolve(), inner)
    ]
    volumes += [f"{host.resolve()}:{inside}:ro" for inside, host in (mounts or {}).items()]
    if writable:
        volumes.append(f"{writable.resolve()}:/out")
    done = subprocess.run(
        ["docker", "run", "--rm", "-i", "--pull", "never", "--platform", "linux/amd64"]
        + ["--network", "none", "-e", f"SOURCE_DATE_EPOCH={BUILT}", *_user()]
        + [*(arg for v in volumes for arg in ("-v", v)), IMAGE, *command],
        input=stdin,
        capture_output=True,
        text=True,
        errors="replace",
    )
    if done.returncode:
        if "No such image" in done.stderr:
            raise BuildError(
                f"image {IMAGE} is missing, create it with:"
                f" docker build --platform linux/amd64 -t {IMAGE} container"
            )
        raise BuildError((done.stdout + done.stderr).strip())
    return done.stdout


def compile_batch(
    tree: Path, jobs: list[Job], includes: list[str], mounts: dict[str, Path] | None = None
) -> list[str | None]:
    """Compile every job in one container. Returns each job's errors, or None.

    Includes are paths inside the container, or absolute host directories.
    Mounts add host directories at fixed places in the container.
    """
    mounts, include_flags = dict(mounts or {}), []
    for n, include in enumerate(includes):
        if Path(include).is_absolute() and Path(include).exists():
            mounts[f"/include/{n}"] = Path(include)
            include = f"/include/{n}"
        include_flags.append(f"-I{include}")

    script = []
    for n, job in enumerate(jobs):
        command = shlex.join(
            [job.compiler, "-c", "-MMD", "-MF", f"/out/{n}.d", *job.flags, *include_flags]
            + [job.source, "-o", f"/out/{n}.o"]
        )
        enter = f"cd {shlex.quote('/tree/' + job.directory)}"
        script.append(f"{{ ( {enter} && {command} ) > /out/{n}.log 2>&1 || rm -f /out/{n}.o; }} &")
        script.append(f'while [ "$(jobs -rp | wc -l)" -ge {PARALLEL} ]; do wait -n; done')
    script.append("wait\n")

    with tempfile.TemporaryDirectory() as scratch:
        out = Path(scratch)
        run_in_container(tree, ["bash", "-s"], mounts, "\n".join(script), out)
        errors = []
        for n, job in enumerate(jobs):
            built = out / f"{n}.o"
            if built.exists():
                job.out.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(built, job.out)
                shutil.copyfile(out / f"{n}.d", job.out.with_suffix(".d"))
                errors.append(None)
            else:
                errors.append((out / f"{n}.log").read_text(errors="replace") or "no output")
        return errors


def image_id() -> str:
    done = subprocess.run(
        ["docker", "image", "inspect", "--format", "{{.Id}}", IMAGE], capture_output=True, text=True
    )
    if done.returncode:
        raise BuildError(done.stderr.strip())
    return done.stdout.strip()


def compile_file(tree: Path, source: str, flags: list[str], includes: list[str], out: Path) -> Path:
    (error,) = compile_batch(tree, [Job(source, tuple(flags), out)], includes)
    if error:
        raise BuildError(error)
    return out
