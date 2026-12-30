"""Get files from the internet, checked by their SHA-256."""

import shutil
import time
import urllib.request
from collections.abc import Sequence
from pathlib import Path

from modtools.inputs import InputError, sha256_file

ROUNDS = 3
PAUSE = 5  # seconds. Some servers give an error page when asked too often


def fetch(addresses: Sequence[str], sha256: str, file: Path) -> None:
    """Ask one address after the other until one gives the right file."""
    problem = ""
    for turn in range(ROUNDS):
        if turn:
            time.sleep(PAUSE)
        for address in addresses:
            request = urllib.request.Request(address, headers={"User-Agent": "uplink-mod-build"})
            try:
                with urllib.request.urlopen(request, timeout=60) as answer, open(file, "wb") as out:
                    shutil.copyfileobj(answer, out)
            except OSError as error:
                problem = f"{address} could not be downloaded: {error}"
                continue
            if sha256_file(file) == sha256:
                return
            problem = f"{file.name}: not the expected version, from {address}"
    file.unlink(missing_ok=True)
    raise InputError(problem)


def move(folder: Path, target: Path) -> None:
    """Put a finished folder in its place, unless another program was faster."""
    try:
        folder.rename(target)
    except OSError:
        if not target.is_dir():
            raise
