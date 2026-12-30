import subprocess

import pytest

from modtools.export import ExportError, apply_tree, export_commits, show_diff
from modtools.inputs import InputError, public_root, write_manifest
from modtools.patchfmt import make_patch

ORIGINAL = {
    "uplink/src/a.cpp": b"void A::Run ()\r\n{\r\n\tfirst;\r\n\tlast;\r\n}",
    "uplink/src/gone.cpp": b"int removed_later;\r\n",
    "lib/long name.h": b"".join(b"int original_%d;\r\n" % i for i in range(12)),
}

LATER = {"contrib/irclib/irc.cpp": b"".join(b"int irc_%d;\r\n" % i for i in range(12))}


def git(repo, *args):
    done = subprocess.run(["git", "-C", str(repo), *args], check=True, capture_output=True)
    return done.stdout.decode()


def new_repo(path):
    path.mkdir()
    git(path, "init", "-q", "-b", "master")
    git(path, "config", "user.name", "tester")
    git(path, "config", "user.email", "tester@example.invalid")
    git(path, "config", "commit.gpgsign", "false")
    return path


def write(tree, files):
    for name, data in files.items():
        (tree / name).parent.mkdir(parents=True, exist_ok=True)
        (tree / name).write_bytes(data)


def commit(repo, message, files=(), remove=()):
    write(repo, dict(files))
    for name in remove:
        (repo / name).unlink()
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "-m", message)


def contents(tree):
    return {
        p.relative_to(tree).as_posix(): p.read_bytes()
        for p in tree.rglob("*")
        if p.is_file() and ".git" not in p.relative_to(tree).parts
    }


@pytest.fixture
def cd(tmp_path):
    write(tmp_path / "cd", ORIGINAL | LATER)
    return tmp_path / "cd"


@pytest.fixture
def private(tmp_path):
    repo = new_repo(tmp_path / "private")
    commit(repo, "Import", ORIGINAL)
    return repo


@pytest.fixture
def public(tmp_path, cd):
    repo = new_repo(tmp_path / "public")
    (repo / "manifests").mkdir()
    write_manifest(cd, repo / "manifests/uplink-1.55.sha256")
    commit(repo, "Start", {"leak-exceptions.txt": b"", ".gitignore": b"*.o\n"})
    return repo


def make_changes(private):
    changed = ORIGINAL["uplink/src/a.cpp"].replace(b"last", b"changed")
    commit(private, "Change a", {"uplink/src/a.cpp": changed})
    commit(private, "Add b", {"uplink/src/b.cpp": b"int b;\n", "data/x.o": bytes(range(256))})
    commit(private, "Remove gone", remove=["uplink/src/gone.cpp"])


def state(private, public):
    ref = subprocess.run(
        ["git", "-C", str(private), "rev-parse", "-q", "--verify", "refs/mod/exported"],
        capture_output=True,
    ).stdout
    return git(public, "rev-parse", "HEAD"), git(public, "status", "--porcelain"), contents(public), ref


def test_file_added_to_the_base_later_is_patched_not_published(private, public, cd, tmp_path):
    name = "contrib/irclib/irc.cpp"
    commit(private, "Add irclib", LATER)
    commit(private, "Change irclib", {name: LATER[name].replace(b"irc_3", b"changed")})
    commit(private, "Add b", {"contrib/own/b.c": b"int b;\n"})
    first = export_commits(private, public, cd)[0]
    assert git(public, "ls-tree", "-r", "--name-only", first, "patches", "src") == ""
    assert [p.name for p in (public / "patches").rglob("*") if p.is_file()] == ["irc.cpp.patch"]
    assert [p.name for p in (public / "src").rglob("*") if p.is_file()] == ["b.c"]
    apply_tree(cd, public, tmp_path / "out")
    assert contents(tmp_path / "out") == contents(private)


def test_root_commit_with_an_unknown_file_is_refused(tmp_path, public, cd):
    private = new_repo(tmp_path / "changed")
    commit(private, "Import", ORIGINAL | {"uplink/src/unknown.cpp": b"int mine;\n"})
    commit(private, "More", {"uplink/src/c.cpp": b"int c;\n"})
    with pytest.raises(ExportError, match="root commit.*unknown.cpp"):
        export_commits(private, public, cd)


def test_history_is_mirrored(private, public, cd):
    make_changes(private)
    ids = export_commits(private, public, cd)
    assert git(public, "log", "--reverse", "--format=%s").split("\n")[1:-1] == [
        "Change a",
        "Add b",
        "Remove gone",
    ]
    assert git(public, "log", "--reverse", "--format=%H").split()[1:] == ids
    assert git(public, "status", "--porcelain") == ""


def test_apply_reproduces_private_tree(private, public, cd, tmp_path):
    make_changes(private)
    export_commits(private, public, cd)
    apply_tree(cd, public, tmp_path / "out")
    assert contents(tmp_path / "out") == contents(private)


def test_reverted_change_leaves_no_patch(private, public, cd):
    make_changes(private)
    commit(private, "Restore a", {"uplink/src/a.cpp": ORIGINAL["uplink/src/a.cpp"]})
    export_commits(private, public, cd)
    assert not (public / "patches/uplink/src/a.cpp.patch").exists()


def test_second_export_is_a_no_op(private, public, cd):
    make_changes(private)
    export_commits(private, public, cd)
    before = state(private, public)
    assert export_commits(private, public, cd) == []
    assert state(private, public) == before


def test_export_continues_after_earlier_export(private, public, cd):
    make_changes(private)
    export_commits(private, public, cd)
    commit(private, "More", {"uplink/src/c.cpp": b"int c;\n"})
    assert len(export_commits(private, public, cd)) == 1
    assert (public / "src/uplink/src/c.cpp").read_bytes() == b"int c;\n"


def test_a_branch_is_exported_to_the_same_branch(private, public, cd):
    make_changes(private)
    export_commits(private, public, cd)
    before = git(public, "rev-parse", "master")
    for repo in (private, public):
        git(repo, "switch", "-q", "-c", "improved")
    commit(private, "Add more", {"uplink/src/more.cpp": b"int more;\n"})
    assert len(export_commits(private, public, cd)) == 1
    assert export_commits(private, public, cd) == []
    assert (public / "src/uplink/src/more.cpp").exists()
    assert git(public, "rev-parse", "master") == before
    for repo in (private, public):
        git(repo, "switch", "-q", "master")
    commit(private, "Go on", {"uplink/src/on.cpp": b"int on;\n"})
    assert len(export_commits(private, public, cd)) == 1
    assert not (public / "src/uplink/src/more.cpp").exists()


def test_export_to_another_branch_is_refused(private, public, cd):
    make_changes(private)
    git(private, "switch", "-q", "-c", "improved")
    with pytest.raises(ExportError, match="improved"):
        export_commits(private, public, cd)


@pytest.mark.parametrize("name", ["leak-exceptions.txt", "untracked.txt"])
def test_dirty_public_repo_is_refused(private, public, name, cd):
    make_changes(private)
    (public / name).write_text("# edited\n")
    before = state(private, public)
    with pytest.raises(ExportError, match="uncommitted"):
        export_commits(private, public, cd)
    assert state(private, public) == before


def test_leak_stops_export_cleanly(private, public, cd):
    make_changes(private)
    git(private, "mv", "lib/long name.h", "lib/renamed.h")
    commit(private, "Rename only")
    before = state(private, public)
    with pytest.raises(ExportError, match="lib/renamed.h"):
        export_commits(private, public, cd)
    assert state(private, public) == before


def test_failed_commit_restores_public_tree(private, public, cd):
    make_changes(private)
    hook = public / ".git/hooks/pre-commit"
    hook.parent.mkdir(exist_ok=True)
    hook.write_text("#!/bin/sh\nexit 1\n")
    hook.chmod(0o755)
    before = state(private, public)
    with pytest.raises(ExportError, match="commit"):
        export_commits(private, public, cd)
    assert state(private, public) == before


def test_merge_commit_is_refused(private, public, cd):
    git(private, "checkout", "-q", "-b", "side")
    commit(private, "Side", {"uplink/src/s.cpp": b"int s;\n"})
    git(private, "checkout", "-q", "master")
    commit(private, "Main", {"uplink/src/m.cpp": b"int m;\n"})
    git(private, "merge", "-q", "--no-ff", "-m", "Merge", "side")
    with pytest.raises(ExportError, match="merge"):
        export_commits(private, public, cd)


def test_apply_refuses_converted_line_endings(cd, public, tmp_path):
    path = cd / "uplink/src/a.cpp"
    path.write_bytes(path.read_bytes().replace(b"\r\n", b"\n"))
    with pytest.raises(InputError, match="uplink/src/a.cpp"):
        apply_tree(cd, public, tmp_path / "out")
    assert not (tmp_path / "out").exists()


def test_apply_refuses_truncated_names(cd, public, tmp_path):
    (cd / "lib/long name.h").rename(cd / "lib/LONG_NAM.H")
    with pytest.raises(InputError, match="lib/long name.h"):
        apply_tree(cd, public, tmp_path / "out")
    assert not (tmp_path / "out").exists()


def test_apply_refuses_existing_output(cd, public, tmp_path):
    (tmp_path / "out").mkdir()
    with pytest.raises(ExportError, match="exists"):
        apply_tree(cd, public, tmp_path / "out")


def test_apply_refuses_paths_outside_the_output(cd, public, tmp_path):
    patch = make_patch("../evil.cpp", b"", b"x\n")
    write(public, {"patches/evil.cpp.patch": patch})
    with pytest.raises(ExportError, match="evil"):
        apply_tree(cd, public, tmp_path / "out")
    assert not (tmp_path / "evil.cpp").exists() and not (tmp_path / "out").exists()


def test_show_diff_includes_removed_lines(private, public, cd):
    make_changes(private)
    export_commits(private, public, cd)
    text = show_diff(cd, public, "uplink/src/a.cpp")
    assert "-\tlast;" in text and "+\tchanged;" in text


def test_published_files_keep_their_line_endings():
    for name in ("patches/uplink/src/x.cpp.patch", "src/uplink/src/x.cpp"):
        assert git(public_root(), "check-attr", "text", name).strip().endswith("unset")


def test_private_root_must_be_the_cd_source(tmp_path, public, cd):
    other = new_repo(tmp_path / "other")
    commit(other, "Import", {**ORIGINAL, "uplink/src/a.cpp": b"already changed\n"})
    commit(other, "Change", {"uplink/src/b.cpp": b"int b;\n"})
    with pytest.raises(ExportError, match="uplink/src/a.cpp"):
        export_commits(other, public, cd)


@pytest.mark.parametrize(
    "body",
    ["By Some Body", "see /home/someone/x", "\n".join(f"int original_{i};" for i in range(12))],
)
def test_commit_message_is_checked(private, public, monkeypatch, body, cd):
    monkeypatch.setattr("modtools.export.private_words", lambda: ["some body", "/home/someone"])
    commit(private, f"Add b\n\n{body}", {"uplink/src/b.cpp": b"int b;\n"})
    before = state(private, public)
    with pytest.raises(ExportError, match="message"):
        export_commits(private, public, cd)
    assert state(private, public) == before


def test_private_words_in_a_file_stop_export(private, public, monkeypatch, cd):
    monkeypatch.setattr("modtools.export.private_words", lambda: ["some body"])
    commit(private, "Add b", {"uplink/src/b.cpp": b"int b; // Some Body\n"})
    with pytest.raises(ExportError, match="uplink/src/b.cpp:1"):
        export_commits(private, public, cd)


def test_private_word_in_a_path_stops_export(private, public, monkeypatch, cd):
    monkeypatch.setattr("modtools.export.private_words", lambda: ["some body"])
    commit(private, "Add b", {"uplink/src/Some Body.cpp": b"int b;\n"})
    before = state(private, public)
    with pytest.raises(ExportError, match="path"):
        export_commits(private, public, cd)
    assert state(private, public) == before


@pytest.mark.parametrize("who", ["AUTHOR", "COMMITTER"])
def test_private_identity_stops_export(private, public, monkeypatch, who, cd):
    monkeypatch.setattr("modtools.export.private_words", lambda: ["some body"])
    commit(private, "Add b", {"uplink/src/b.cpp": b"int b;\n"})
    before = state(private, public)
    monkeypatch.setenv(f"GIT_{who}_NAME", "Some Body")
    with pytest.raises(ExportError, match="identity"):
        export_commits(private, public, cd)
    assert state(private, public) == before


NEW = "uplink/src/new part.cpp"
SOURCE = "lib/long name.h"
MOVED = b"int added;\r\n" + ORIGINAL[SOURCE]


def moved(public, *entries):
    text = "# file, tab, original\n" + "".join(f"{name}\t{source}\n" for name, source in entries)
    commit(public, "Say what moved", {"lists/moved.txt": text.encode()})


def test_new_file_with_an_entry_becomes_a_patch(private, public, cd, tmp_path):
    moved(public, (NEW, "uplink/src/a.cpp"), (NEW, SOURCE))
    commit(private, "Move", {NEW: MOVED})
    export_commits(private, public, cd)
    assert not (public / "src").exists()
    patch = (public / "patches" / f"{NEW}.patch").read_bytes()
    assert patch.startswith(b"uplink-patch 3\n") and b"original_" not in patch
    apply_tree(cd, public, tmp_path / "out")
    assert contents(tmp_path / "out") == contents(private)


def test_changed_file_with_an_entry_copies_too(private, public, cd, tmp_path):
    moved(public, ("uplink/src/a.cpp", SOURCE))
    commit(private, "Move", {"uplink/src/a.cpp": ORIGINAL["uplink/src/a.cpp"] + b"\r\n" + MOVED})
    export_commits(private, public, cd)
    apply_tree(cd, public, tmp_path / "out")
    assert contents(tmp_path / "out") == contents(private)


def test_new_file_without_an_entry_stays_in_src(private, public, cd):
    moved(public, ("uplink/src/other.cpp", SOURCE))
    commit(private, "Add", {NEW: b"int b;\n"})
    export_commits(private, public, cd)
    assert (public / "src" / NEW).read_bytes() == b"int b;\n"
    commit(private, "Move", {NEW: MOVED})
    with pytest.raises(ExportError, match="original text"):
        export_commits(private, public, cd)


@pytest.mark.parametrize("line", [f"{NEW}\tlib/none.h", NEW, f"{NEW}\tlib/none.h\tmore", f"\t{SOURCE}"])
def test_wrong_entry_is_refused(private, public, cd, tmp_path, line):
    commit(public, "Say what moved", {"lists/moved.txt": f"{line}\n".encode()})
    commit(private, "Move", {NEW: MOVED})
    before = state(private, public)
    with pytest.raises(ExportError, match="moved.txt:1"):
        export_commits(private, public, cd)
    assert state(private, public) == before
    with pytest.raises(ExportError, match="moved.txt:1"):
        apply_tree(cd, public, tmp_path / "out")


def test_refused_patch_writes_nothing(private, public, cd, tmp_path):
    moved(public, (NEW, SOURCE))
    commit(private, "Move", {NEW: MOVED})
    export_commits(private, public, cd)
    path = public / "patches" / f"{NEW}.patch"
    good = path.read_bytes()
    for bad in (b"lib/other.h", b"../cd/lib/long name.h"):
        path.write_bytes(good.replace(SOURCE.encode(), bad))
        with pytest.raises(ExportError, match="new part.cpp"):
            apply_tree(cd, public, tmp_path / "out")
        assert not (tmp_path / "out").exists()
    path.write_bytes(good)
    write(public, {"lists/moved.txt": b""})
    with pytest.raises(ExportError, match="new part.cpp: not an original file"):
        apply_tree(cd, public, tmp_path / "out")


def test_diff_of_a_moved_file_is_shown(private, public, cd):
    moved(public, (NEW, SOURCE))
    commit(private, "Move", {NEW: MOVED})
    export_commits(private, public, cd)
    text = show_diff(cd, public, NEW)
    assert "+int added;" in text and "+int original_3;" in text
