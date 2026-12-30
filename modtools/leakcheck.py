"""Find original Uplink text in files that are about to be published."""

import os
import pwd
import subprocess
import unicodedata
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path

from modtools.inputs import InputError, one_folder, tree_files
from modtools.patchfmt import added_lines, is_trivial, plain

LIMIT = 10
WINDOW = LIMIT + 1
SHARE = 0.3  # of a file, once more than LIMIT lines are original

Line = tuple[int, bytes]


@dataclass(frozen=True)
class Leak:
    public_file: str
    original_file: str
    line: int
    length: int


def _significant(lines: list[bytes]) -> list[Line]:
    numbered = ((number, plain(line)) for number, line in enumerate(lines, 1))
    return [(number, line) for number, line in numbered if not is_trivial(line)]


def public_files(tree: Path) -> list[str]:
    if (tree / ".git").exists():
        command = ["git", "-C", str(tree), "ls-files", "-z", "-co", "--exclude-standard"]
        output = subprocess.run(command, check=True, capture_output=True).stdout
        names = {name for name in output.decode().split("\0") if name}
        return sorted(name for name in names if (tree / name).is_file())
    return sorted(p.relative_to(tree).as_posix() for p in tree.rglob("*") if p.is_file())


def read_exceptions(path: Path) -> set[tuple[str, str]]:
    allowed = set()
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) != 3 or not fields[2].strip():
            raise ValueError(f"{path.name}:{number}: expected two files and a reason")
        allowed.add((fields[0], fields[1]))
    return allowed


class Originals:
    """The original source and other people's, prepared for looking up public text in it."""

    def __init__(self, tree: Path, exceptions: Path, others: dict[str, bytes] | None = None):
        self.allowed = read_exceptions(exceptions)
        self.raw = {name: (tree / name).read_bytes() for name in tree_files(tree)}
        if not self.raw:
            raise InputError(f"no original source found in {tree}")
        self.raw |= others or {}
        self.lines = {
            name: [line for _, line in _significant(data.split(b"\n"))]
            for name, data in self.raw.items()
        }
        self.windows = defaultdict(list)
        self.counts = defaultdict(dict)  # line to how often each file has it
        for name, lines in self.lines.items():
            for i in range(len(lines) - WINDOW + 1):
                self.windows[tuple(lines[i : i + WINDOW])].append((name, i))
            for line, count in Counter(lines).items():
                self.counts[line][name] = count

    def leaks(self, public_name: str, data: bytes) -> list[Leak]:
        is_patch = public_name.startswith("patches/") and public_name.endswith(".patch")
        text = _significant(added_lines(data) if is_patch else data.split(b"\n"))
        permitted = {name for name in self.raw if (public_name, name) not in self.allowed}

        copy = _whole_copy(data, [line for _, line in text], self.raw, self.lines, permitted)
        if copy:
            return [Leak(public_name, copy, 1, len(text))]

        leaks, i = [], 0
        while i <= len(text) - WINDOW:
            key = tuple(line for _, line in text[i : i + WINDOW])
            runs = [
                (_run_length(text, i, self.lines[name], j), name)
                for name, j in self.windows.get(key, ())
                if name in permitted
            ]
            if not runs:
                i += 1
                continue
            length, name = max(runs)
            leaks.append(Leak(public_name, name, text[i][0], length))
            i += length
        return leaks or self._scattered(public_name, text, permitted)

    def _scattered(self, public_name: str, text: list[Line], permitted) -> list[Leak]:
        """A file that is largely original, with edits in between."""
        shared = Counter()
        for line, count in Counter(line for _, line in text).items():
            for name, original in self.counts.get(line, {}).items():
                if name in permitted:
                    shared[name] += min(count, original)
        if not shared:
            return []
        count, name = max((count, name) for name, count in shared.items())
        if count <= LIMIT or count < SHARE * len(text):
            return []
        return [Leak(public_name, name, 1, count)]


def find_leaks(public_tree: Path, original_tree: Path, exceptions: Path) -> list[Leak]:
    originals = Originals(original_tree, exceptions)
    return [
        leak
        for name in public_files(public_tree)
        for leak in originals.leaks(name, (public_tree / name).read_bytes())
    ]


def _git(repo: Path, *args: str) -> bytes:
    return subprocess.run(
        ["git", "-C", str(repo), *args], check=True, capture_output=True
    ).stdout


def staged_files(repo: Path) -> list[tuple[str, bytes]]:
    entries = _git(repo, "ls-files", "-s", "-z").decode().split("\0")[:-1]
    fields = [entry.split("\t", 1) for entry in entries]
    return [(name, _git(repo, "cat-file", "blob", info.split()[1])) for info, name in fields]


def history_files(repo: Path) -> list[tuple[str, str, bytes]]:
    """Every version of every file and every message, on every branch and tag."""
    found, seen = [], set()
    for commit in _git(repo, "rev-list", "--reverse", "--all").decode().split():
        short = commit[:10]
        message = _git(repo, "log", "-1", "--format=%an %ae%n%cn %ce%n%B", commit)
        found.append((short, "message", message))
        for entry in _git(repo, "ls-tree", "-r", "-z", commit).decode().split("\0")[:-1]:
            info, name = entry.split("\t", 1)
            blob = info.split()[2]
            if info.split()[1] == "blob" and (name, blob) not in seen:
                seen.add((name, blob))
                found.append((short, name, _git(repo, "cat-file", "blob", blob)))
    tags = _git(repo, "for-each-ref", "--format=%(objecttype) %(objectname) %(refname:short)", "refs/tags")
    for line in tags.decode().splitlines():
        kind, number, name = line.split(" ", 2)
        content = _git(repo, "cat-file", "tag", number) if kind == "tag" else b""
        found.append((number[:10], f"tag {name}", content))
    return found


def private_words() -> list[str]:
    """Words of this machine's user that must not be published. Never stored."""
    if one_folder():  # people who send a pull request may sign it with their name
        return [str(Path.home())]
    words = [str(Path.home()), pwd.getpwuid(os.getuid()).pw_gecos.split(",")[0]]
    for key in ("user.name", "user.email"):
        done = subprocess.run(["git", "config", "--global", key], capture_output=True, text=True)
        words.append(done.stdout.strip())
    return sorted({word for word in words if len(word) > 3})


def _folded(text: str) -> str:
    """Text without case and accents, so that every spelling of a name is equal."""
    split = unicodedata.normalize("NFKD", text)
    return "".join(c for c in split if not unicodedata.combining(c)).casefold()


def lines_with(data: bytes, words: list[str]) -> list[int]:
    wanted = [_folded(word) for word in words]
    try:
        readings = [data.decode()]
    except UnicodeDecodeError:
        readings = [data.decode(name, errors="replace") for name in ("cp1250", "cp1252", "utf-8")]
    return sorted(
        {
            number
            for text in readings
            for number, line in enumerate(_folded(text).split("\n"), 1)
            if any(word in line for word in wanted)
        }
    )


def next_identity(repo: Path) -> bytes:
    """The author and committer that the next commit in this repository gets."""
    return _git(repo, "var", "GIT_AUTHOR_IDENT") + _git(repo, "var", "GIT_COMMITTER_IDENT")


def _whole_copy(data, text, raw, originals, permitted) -> str | None:
    if not data:
        return None
    for name in sorted(permitted):
        if data == raw[name] or (text and text == originals[name]):
            return name
    return None


def _run_length(text: list[Line], i: int, original: list[bytes], j: int) -> int:
    length = 0
    while (
        i + length < len(text)
        and j + length < len(original)
        and text[i + length][1] == original[j + length]
    ):
        length += 1
    return length
