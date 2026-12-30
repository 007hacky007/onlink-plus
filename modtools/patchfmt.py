"""A patch format that never contains the text it removes.

Ordinary diffs quote the original around and under every change. This one
stores only the new lines and where they go, tied to the hash of the original
file. A longer passage that already stands in the original is not repeated either,
the patch only says which lines to copy. For text that moved, this can be another
original file. See README.md for the layout.
"""

import hashlib
import heapq
import re
from collections import defaultdict
from dataclasses import dataclass
from difflib import SequenceMatcher
from itertools import groupby

# version 2 can copy from the original of the file, version 3 also from other originals
MAGIC = {n: b"uplink-patch %d\n" % n for n in (1, 2, 3)}
MARKS = b"/*+->|"
SHORTEST = 4  # lines with content that a copy needs
TEXT = re.compile(rb'"[^"]{40}')  # a long text counts like three lines
NO_NEWLINE = b"\\ no newline\n"
DEFINITION = re.compile(rb"^(?=[A-Za-z_~])[^;#]*?((?:\w+\s*::\s*)?~?\w+)\s*\(")


class PatchError(Exception):
    """A patch is malformed or does not fit the file it is applied to."""


@dataclass(frozen=True)
class Copy:
    """Lines of the original file, or of another one, counted from 1."""

    start: int
    count: int
    source: str = ""


@dataclass(frozen=True)
class Hunk:
    start: int
    deleted: int
    added: list[bytes | Copy]


@dataclass(frozen=True)
class Patch:
    path: str
    base: str
    result: str
    hunks: list[Hunk]


def split_lines(data: bytes) -> list[bytes]:
    """Split after LF only, so CR and form feeds stay inside their line."""
    lines = data.split(b"\n")
    last = lines.pop()
    return [line + b"\n" for line in lines] + ([last] if last else [])


def _digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _enclosing(lines: list[bytes], start: int) -> bytes:
    for line in reversed(lines[:start]):
        if line.startswith(b"}"):
            break
        match = DEFINITION.match(line)
        if match and not line.rstrip().endswith(b";"):
            return re.sub(rb"\s", b"", match[1])
    return b"-"


def plain(line: bytes) -> bytes:
    """A line without spacing and without comment, quote or diff marks in front."""
    return b"".join(line.split()).lstrip(MARKS)


def is_trivial(line: bytes) -> bool:
    return (
        len(line) < 4
        or line.startswith(b"#include")
        or not any(chr(c).isalpha() for c in line if c < 128)
    )


def _runs(old: list[bytes], new: list[bytes]) -> list[tuple[int, int, int]]:
    """Every passage of new that also stands in old: length, place in new, place in old."""
    places, found = defaultdict(list), []
    for y, line in enumerate(old):
        places[line].append(y)
    current = {}  # length of the run that ends with this line, by place in old
    for x, line in enumerate([*new, None]):
        following = {y: current.get(y - 1, 0) + 1 for y in places.get(line, ())}
        for y, length in current.items():
            if y + 1 not in following:
                found.append((length, x - length, y - length + 1))
        current = following
    return found


def _with_copies(
    old: list[bytes], new: list[bytes], source: str = "", shortest: int = SHORTEST
) -> list[bytes | Copy]:
    """New lines, with a copy for each longer passage. The longest one goes first."""
    content = [0 if is_trivial(plain(line)) else 3 if TEXT.search(line) else 1 for line in new]
    if sum(content) < shortest:
        return list(new)
    waiting = [(-length, x, y) for length, x, y in _runs(old, new) if length >= min(shortest, 2)]
    heapq.heapify(waiting)
    taken, chosen = [False] * len(new), {}
    while waiting:
        length, x, y = heapq.heappop(waiting)
        length = -length
        if sum(content[x : x + length]) < shortest:
            continue
        if not any(taken[x : x + length]):
            chosen[x] = Copy(y + 1, length, source)
            taken[x : x + length] = [True] * length
            continue
        start = None  # an earlier copy covers a part, so try what is left on each side
        for i in range(x, x + length + 1):
            free = i < x + length and not taken[i]
            if free and start is None:
                start = i
            elif not free and start is not None:
                heapq.heappush(waiting, (start - i, start, y + start - x))
                start = None
    out, x = [], 0
    while x < len(new):
        out.append(chosen.get(x, new[x]))
        x += chosen[x].count if x in chosen else 1
    return out


def _with_other_copies(
    added: list[bytes | Copy], others: dict[str, list[bytes]], shortest: int
) -> list[bytes | Copy]:
    """What the file's own original does not have is looked for in the others, in their order."""
    for source, lines in others.items():
        out = []
        for is_copy, entries in groupby(added, lambda entry: isinstance(entry, Copy)):
            out += entries if is_copy else _with_copies(lines, list(entries), source, shortest)
        added = out
    return added


def make_patch(path: str, old: bytes, new: bytes, others: dict[str, bytes] | None = None) -> bytes:
    """What turns old into new. Others are more original files it may copy from, by path."""
    sources = {name: split_lines(data) for name, data in (others or {}).items()}
    a, b = split_lines(old), split_lines(new)
    out = [
        b"file " + path.encode() + b"\n",
        b"base-sha256 " + _digest(old).encode() + b"\n",
        b"result-sha256 " + _digest(new).encode() + b"\n",
    ]
    version = 1
    # A file that moved is all new, so every original line in it would show. Not even one may.
    shortest = SHORTEST if a else 1
    for tag, i1, i2, j1, j2 in SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if tag == "equal":
            continue
        name = _enclosing(a, i1 + 1)
        added = _with_other_copies(_with_copies(a, b[j1:j2]), sources, shortest)
        out.append(b"@@ %d %d %d %s\n" % (i1 + 1, i2 - i1, len(added), name))
        for line in added:
            if isinstance(line, Copy):
                place = b" " + line.source.encode() if line.source else b""
                out.append(b"=%d %d%s\n" % (line.start, line.count, place))
                version = max(version, 3 if place else 2)
                continue
            out.append(b"+" + line)
            if not line.endswith(b"\n"):
                out.append(b"\n" + NO_NEWLINE)
    return b"".join([MAGIC[version], *out])


def _entry(line: bytes, magic: bytes, path: str) -> bytes | Copy:
    if line.startswith(b"+"):
        return line[1:]
    if magic != MAGIC[1] and (copy := re.fullmatch(rb"=(\d+) (\d+)(?: (.+))?\n", line)):
        if magic == MAGIC[3] or not copy[3]:
            return Copy(int(copy[1]), int(copy[2]), (copy[3] or b"").decode())
    raise PatchError(f"{path}: bad line in a hunk")


def parse_patch(data: bytes) -> Patch:
    lines = split_lines(data)
    # Old commits have another word there
    if lines:
        lines[0] = re.sub(rb"^[a-z]+-patch (?=\d\n)", b"uplink-patch ", lines[0])
    if len(lines) < 4 or lines[0] not in MAGIC.values():
        raise PatchError("not such a patch")
    fields = []
    for line, key in zip(lines[1:4], (b"file ", b"base-sha256 ", b"result-sha256 ")):
        if not line.startswith(key):
            raise PatchError(f"bad header, expected {key.decode().strip()}")
        fields.append(line[len(key) : -1].decode())
    hunks, i = [], 4
    while i < len(lines):
        head = re.fullmatch(rb"@@ (\d+) (\d+) (\d+) \S+\n", lines[i])
        if not head:
            raise PatchError(f"{fields[0]}: bad hunk header")
        start, deleted, count = (int(n) for n in head.groups())
        added = [_entry(line, lines[0], fields[0]) for line in lines[i + 1 : i + 1 + count]]
        if len(added) != count:
            raise PatchError(f"{fields[0]}: hunk is cut short")
        i += 1 + count
        if added and isinstance(added[-1], bytes) and i < len(lines) and lines[i] == NO_NEWLINE:
            added[-1] = added[-1][:-1]
            i += 1
        hunks.append(Hunk(start, deleted, added))
    return Patch(*fields, hunks)


def _copied(copy: Copy, own: list[bytes], others: dict[str, bytes], path: str) -> list[bytes]:
    if copy.source and copy.source not in others:
        raise PatchError(f"{path}: copies from {copy.source}, which is not an original file")
    lines = split_lines(others[copy.source]) if copy.source else own
    first, last = copy.start - 1, copy.start - 1 + copy.count
    if not 0 <= first < last <= len(lines):
        raise PatchError(
            f"{path}: a copy of {copy.count} lines from line {copy.start}"
            f" lies outside the original file {copy.source}".rstrip()
        )
    return lines[first:last]


def apply_patch(patch: bytes, old: bytes, others: dict[str, bytes] | None = None) -> bytes:
    parsed = parse_patch(patch)
    if _digest(old) != parsed.base:
        raise PatchError(f"{parsed.path}: the original file is not the expected version")
    lines, out, position = split_lines(old), [], 0
    for hunk in parsed.hunks:
        out += lines[position : hunk.start - 1]
        for line in hunk.added:
            if isinstance(line, bytes):
                out.append(line)
            else:
                out += _copied(line, lines, others or {}, parsed.path)
        position = hunk.start - 1 + hunk.deleted
    new = b"".join(out + lines[position:])
    if _digest(new) != parsed.result:
        raise PatchError(f"{parsed.path}: the patched file does not match its hash")
    return new


def patch_path(patch: bytes) -> str:
    return parse_patch(patch).path


def added_lines(patch: bytes) -> list[bytes]:
    """The lines whose text is in the patch, so without copies."""
    lines = (line for hunk in parse_patch(patch).hunks for line in hunk.added)
    return [line for line in lines if isinstance(line, bytes)]
