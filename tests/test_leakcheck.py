import hashlib
import subprocess

import pytest

from modtools.__main__ import main
from modtools.inputs import InputError, write_manifest
from modtools.leakcheck import (
    Leak,
    Originals,
    find_leaks,
    history_files,
    lines_with,
    private_words,
    staged_files,
)
from modtools.patchfmt import make_patch


def code(n, start=0):
    return [f"statement_number_{i} = {i};" for i in range(start, start + n)]


def filler(n):
    return [f"unrelated_{i}();" for i in range(n)]


@pytest.fixture
def trees(tmp_path):
    """An original tree with one 40-line file, and an empty public tree."""
    original, public = tmp_path / "original", tmp_path / "public"
    (original / "uplink/src").mkdir(parents=True)
    (original / "contrib").mkdir()
    (public / "src").mkdir(parents=True)
    (original / "uplink/src/big.cpp").write_text("\r\n".join(code(40)) + "\r\n")
    exceptions = tmp_path / "exceptions.txt"
    exceptions.write_text("# none\n")
    return original, public, exceptions


def test_ten_shared_lines_pass(trees):
    original, public, exceptions = trees
    lines = filler(3) + code(10, 5) + filler(3)
    (public / "src/new.cpp").write_text("\n".join(lines))
    assert find_leaks(public, original, exceptions) == []


def test_eleven_shared_lines_fail(trees):
    original, public, exceptions = trees
    lines = filler(3) + code(11, 5) + filler(3)
    (public / "src/new.cpp").write_text("\n".join(lines))
    assert find_leaks(public, original, exceptions) == [
        Leak("src/new.cpp", "uplink/src/big.cpp", 4, 11)
    ]


def test_reindented_copy_with_blank_lines_is_found(trees):
    original, public, exceptions = trees
    lines = [x for line in code(12) for x in ("\t\t" + line, "", "{")]
    (public / "src/new.cpp").write_text("\n".join(lines))
    (leak,) = find_leaks(public, original, exceptions)
    assert leak.length == 12


def test_whole_short_file_is_found(trees):
    original, public, exceptions = trees
    (original / "uplink/src/tiny.h").write_bytes(b"int a;\r\nint bcd;\r\nint efg;\r\n")
    (public / "src/copy.h").write_bytes(b"int a;\nint bcd;\nint efg;\n")
    assert find_leaks(public, original, exceptions) == [
        Leak("src/copy.h", "uplink/src/tiny.h", 1, 3)
    ]


def test_identical_binary_file_is_found(trees):
    original, public, exceptions = trees
    (original / "uplink/src/icon.ico").write_bytes(bytes(range(9)))
    (public / "src/icon.ico").write_bytes(bytes(range(9)))
    (leak,) = find_leaks(public, original, exceptions)
    assert leak.original_file == "uplink/src/icon.ico"


def test_patch_added_lines_are_checked(trees):
    original, public, exceptions = trees
    (public / "patches").mkdir()
    new = "\n".join(code(15)).encode()
    (public / "patches/x.cpp.patch").write_bytes(make_patch("uplink/src/x.cpp", b"old\n", new))
    (leak,) = find_leaks(public, original, exceptions)
    assert (leak.public_file, leak.length) == ("patches/x.cpp.patch", 15)


def test_contrib_is_not_original_uplink_source(trees):
    original, public, exceptions = trees
    text = "\n".join(filler(30))
    (original / "contrib/zlib.c").write_text(text)
    (public / "src/zlib.c").write_text(text)
    assert find_leaks(public, original, exceptions) == []


def test_ignored_files_are_skipped_in_a_git_checkout(trees):
    original, public, exceptions = trees
    subprocess.run(["git", "init", "-q", str(public)], check=True)
    (public / ".gitignore").write_text("scratch/\n")
    (public / "scratch").mkdir()
    for name in ("scratch/a.cpp", "src/b.cpp"):
        (public / name).write_text("\n".join(code(20)))
    assert [leak.public_file for leak in find_leaks(public, original, exceptions)] == [
        "src/b.cpp"
    ]


def test_exception_with_reason_is_honoured(trees):
    original, public, exceptions = trees
    (public / "src/new.cpp").write_text("\n".join(code(20)))
    exceptions.write_text("src/new.cpp\tuplink/src/big.cpp\tgenerated table\n")
    assert find_leaks(public, original, exceptions) == []


def test_exception_without_reason_raises(trees):
    original, public, exceptions = trees
    exceptions.write_text("src/new.cpp\tuplink/src/big.cpp\t\n")
    with pytest.raises(ValueError, match="reason"):
        find_leaks(public, original, exceptions)


def test_missing_originals_are_an_error(trees, tmp_path):
    _, public, exceptions = trees
    (tmp_path / "empty").mkdir()
    with pytest.raises(InputError, match="no original"):
        find_leaks(public, tmp_path / "empty", exceptions)


def test_command_refuses_an_incomplete_original(monkeypatch, tmp_path, capsys):
    (tmp_path / "inputs/uplink155/uplink/src").mkdir(parents=True)
    (tmp_path / "inputs/uplink155/uplink/src/a.cpp").write_text("x\n")
    monkeypatch.setattr("modtools.inputs.workspace", lambda: tmp_path)
    assert main(["leakcheck"]) == 1
    assert "missing" in capsys.readouterr().err


def test_renamed_file_with_scattered_edits_is_found(trees):
    original, public, exceptions = trees
    lines = [f"edited_{i}();" if i % 4 == 0 else line for i, line in enumerate(code(40))]
    (public / "src/renamed.cpp").write_text("\n".join(lines))
    (leak,) = find_leaks(public, original, exceptions)
    assert (leak.original_file, leak.length) == ("uplink/src/big.cpp", 30)


@pytest.mark.parametrize("prefix", ["-", "+", "// ", "/// ", " * ", "> "])
def test_prefixed_copy_is_found(trees, prefix):
    original, public, exceptions = trees
    (public / "src/notes.md").write_text("\n".join(prefix + line for line in code(20)))
    (leak,) = find_leaks(public, original, exceptions)
    assert leak.length == 20


def test_respaced_copy_is_found(trees):
    original, public, exceptions = trees
    lines = [line.replace(" = ", "=\t") for line in code(20)]
    (public / "src/new.cpp").write_text("\n".join(lines))
    (leak,) = find_leaks(public, original, exceptions)
    assert leak.length == 20


def commit_all(repo, message):
    subprocess.run(["git", "-C", str(repo), "add", "-A"], check=True)
    identity = ["-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "commit.gpgsign=false"]
    subprocess.run(["git", "-C", str(repo), *identity, "commit", "-qm", message], check=True)


@pytest.fixture
def history(trees):
    original, public, exceptions = trees
    subprocess.run(["git", "init", "-q", str(public)], check=True)
    (public / "src/a.cpp").write_text("int a;\n")
    commit_all(public, "Start")
    return original, public, exceptions


def test_history_finds_a_leak_that_was_removed_later(history):
    original, public, exceptions = history
    (public / "src/b.cpp").write_text("\n".join(code(20)))
    commit_all(public, "Add b")
    (public / "src/b.cpp").unlink()
    commit_all(public, "Remove b")
    assert find_leaks(public, original, exceptions) == []
    originals = Originals(original, exceptions)
    (leak,) = [x for _, name, data in history_files(public) for x in originals.leaks(name, data)]
    assert leak.public_file == "src/b.cpp" and leak.length == 20


def test_history_checks_commit_messages(history):
    original, public, exceptions = history
    (public / "src/a.cpp").write_text("int b;\n")
    commit_all(public, "Change a\n\n" + "\n".join(code(20)))
    originals = Originals(original, exceptions)
    (leak,) = [x for _, name, data in history_files(public) for x in originals.leaks(name, data)]
    assert leak.public_file == "message"


def test_staged_text_is_checked_even_if_the_file_was_cleaned(history):
    original, public, exceptions = history
    (public / "src/a.cpp").write_text("\n".join(code(20)))
    subprocess.run(["git", "-C", str(public), "add", "-A"], check=True)
    (public / "src/a.cpp").write_text("int a;\n")
    originals = Originals(original, exceptions)
    (leak,) = [x for name, data in staged_files(public) for x in originals.leaks(name, data)]
    assert leak.public_file == "src/a.cpp"


def test_private_words_are_found():
    data = b"path /home/someone/work\nfine\nby Some Body\n"
    assert lines_with(data, ["/home/someone", "some body"]) == [1, 3]


def test_private_words_come_from_this_machine(monkeypatch):
    from pathlib import Path

    assert str(Path.home()) in private_words()


def place_originals(original, workspace, public):
    """Put both versions where the commands look for them."""
    (public / "manifests").mkdir()
    write_manifest(original, public / "manifests/uplink-1.55.sha256")
    (workspace / "inputs/cd/source").mkdir(parents=True)
    old = workspace / "inputs/cd/source/old.cpp"
    old.write_text("\n".join(f"old_{i}();" for i in range(30)))
    mod = workspace / "inputs/stormchild/uplink/Denial/mod.cpp"
    mod.parent.mkdir(parents=True)
    mod.write_text("\n".join(f"mod_{i}();" for i in range(30)))
    tool = original / "tools/tool.cpp"
    tool.parent.mkdir()
    tool.write_text("\n".join(f"tool_{i}();" for i in range(30)))
    (public / "manifests/devcd-1.31-rest.sha256").write_text("")
    for path, name, manifest in (
        (old, "source/old.cpp", "devcd-1.31"),
        (mod, "uplink/Denial/mod.cpp", "stormchild"),
        (tool, "tools/tool.cpp", "uplink-1.55-rest"),
    ):
        text = f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {name}\n"
        (public / f"manifests/{manifest}.sha256").write_text(text)
    original.rename(workspace / "inputs/uplink155")


@pytest.mark.parametrize(
    "prefix,shown",
    [
        ("old", "1.31:source/old.cpp"),
        ("mod", "stormchild:uplink/Denial/mod.cpp"),
        ("tool", "1.55:tools/tool.cpp"),
    ],
)
def test_text_of_other_sources_is_found(monkeypatch, tmp_path, history, capsys, prefix, shown):
    original, public, _ = history
    (public / "leak-exceptions.txt").write_text("")
    place_originals(original, tmp_path, public)
    monkeypatch.setattr("modtools.inputs.workspace", lambda: tmp_path)
    monkeypatch.setattr("modtools.inputs.public_root", lambda: public)
    monkeypatch.setattr("modtools.leakcheck.private_words", lambda: ["some body"])
    assert main(["leakcheck"]) == 0
    (public / "src/b.cpp").write_text("\n".join(f"{prefix}_{i}();" for i in range(20)))
    commit_all(public, "Add b")
    assert main(["leakcheck"]) == 1
    assert shown in capsys.readouterr().out


@pytest.mark.parametrize("missing", ["cd", "stormchild"])
def test_leak_check_insists_on_every_source(monkeypatch, tmp_path, history, capsys, missing):
    original, public, _ = history
    (public / "leak-exceptions.txt").write_text("")
    place_originals(original, tmp_path, public)
    (tmp_path / "inputs" / missing).rename(tmp_path / "elsewhere")
    monkeypatch.setattr("modtools.inputs.workspace", lambda: tmp_path)
    monkeypatch.setattr("modtools.inputs.public_root", lambda: public)
    assert main(["leakcheck"]) == 1
    assert "missing" in capsys.readouterr().err


def test_command_checks_staged_files_and_history(monkeypatch, tmp_path, history, capsys):
    original, public, exceptions = history
    (public / "leak-exceptions.txt").write_text("")
    place_originals(original, tmp_path, public)
    monkeypatch.setattr("modtools.inputs.workspace", lambda: tmp_path)
    monkeypatch.setattr("modtools.inputs.public_root", lambda: public)
    monkeypatch.setattr("modtools.leakcheck.private_words", lambda: ["some body"])
    for who in ("AUTHOR", "COMMITTER"):  # a new computer knows none
        monkeypatch.setenv(f"GIT_{who}_NAME", "tester")
        monkeypatch.setenv(f"GIT_{who}_EMAIL", "tester@example.invalid")
    (public / "src/b.cpp").write_text("// Some Body\n")
    commit_all(public, "Add b")
    (public / "src/b.cpp").write_text("int b;\n")
    commit_all(public, "Clean b")
    assert main(["leakcheck"]) == 0
    assert main(["leakcheck", "--staged"]) == 0
    assert main(["leakcheck", "--history"]) == 1
    assert ":src/b.cpp:1: private word" in capsys.readouterr().out


def test_commit_hook_runs_the_staged_check():
    from modtools.inputs import public_root

    hook = public_root() / "hooks/pre-commit"
    assert hook.stat().st_mode & 0o100 and "leakcheck --staged" in hook.read_text()


@pytest.mark.parametrize("encoding", ["utf-8", "cp1250"])
@pytest.mark.parametrize("text", ["ŽOFIE ČERNÁ", "Žofie Černá", "zofie cerna"])
def test_private_words_match_in_any_case_accent_and_encoding(text, encoding):
    assert lines_with(b"x\n" + text.encode(encoding), ["Žofie Černá"]) == [2]


def test_decomposed_accents_match():
    import unicodedata

    data = unicodedata.normalize("NFD", "Žofie Černá").encode()
    assert lines_with(data, ["Žofie Černá"]) == [1]


def test_history_includes_committers_and_tags(history):
    _, public, _ = history
    committer = ["-c", "user.name=Other Person", "-c", "user.email=o@example.invalid"]
    git = ["git", "-C", str(public), *committer]
    subprocess.run([*git, "commit", "-q", "--amend", "--no-edit", "--no-gpg-sign"], check=True)
    subprocess.run([*git, "tag", "--no-sign", "-a", "v1", "-m", "Tagged text"], check=True)
    found = {name: data for _, name, data in history_files(public)}
    assert b"Other Person" in found["message"]
    assert b"Other Person" in found["tag v1"] and b"Tagged text" in found["tag v1"]


@pytest.mark.parametrize("problem", ["path", "identity"])
def test_command_checks_paths_and_the_next_author(monkeypatch, tmp_path, history, capsys, problem):
    original, public, _ = history
    (public / "leak-exceptions.txt").write_text("")
    place_originals(original, tmp_path, public)
    monkeypatch.setattr("modtools.inputs.workspace", lambda: tmp_path)
    monkeypatch.setattr("modtools.inputs.public_root", lambda: public)
    monkeypatch.setattr("modtools.leakcheck.private_words", lambda: ["some body"])
    name = "Some Body" if problem == "identity" else "t"
    for key, value in (("user.name", name), ("user.email", "t@example.invalid")):
        subprocess.run(["git", "-C", str(public), "config", key, value], check=True)
    if problem == "path":
        (public / "src/Some Body.cpp").write_text("int b;\n")
    subprocess.run(["git", "-C", str(public), "add", "-A"], check=True)
    assert main(["leakcheck", "--staged"]) == 1
    assert f"private word in the {problem}" in capsys.readouterr().out


def test_leak_check_reads_patches_with_copies(trees):
    original, public, exceptions = trees
    other = original / "uplink/src/other.cpp"
    old = "".join(f"other_{n} ();\n" for n in range(20))
    other.write_text(old)
    path = public / "patches/uplink/src/other.cpp.patch"
    path.parent.mkdir(parents=True)
    copied = "".join(f"other_{n} ();\n" for n in range(3, 18))
    path.write_bytes(make_patch("uplink/src/other.cpp", old.encode(), f"{old}new ();\n{copied}".encode()))
    assert b"\n=4 15\n" in path.read_bytes()
    assert find_leaks(public, original, exceptions) == []
    foreign = "\n".join(code(11)) + "\n"  # from big.cpp, which this patch cannot copy from
    path.write_bytes(make_patch("uplink/src/other.cpp", old.encode(), f"{old}{copied}{foreign}".encode()))
    (leak,) = find_leaks(public, original, exceptions)
    assert (leak.original_file, leak.length) == ("uplink/src/big.cpp", 11)


def test_moved_text_is_not_in_the_patch(trees):
    original, public, exceptions = trees
    big = (original / "uplink/src/big.cpp").read_bytes()
    path = public / "patches/uplink/src/moved.cpp.patch"
    path.parent.mkdir(parents=True)
    path.write_bytes(make_patch("uplink/src/moved.cpp", b"", b"new ();\r\n" + big, {"big.cpp": big}))
    assert find_leaks(public, original, exceptions) == []
    path.write_bytes(make_patch("uplink/src/moved.cpp", b"", b"new ();\r\n" + big))
    assert [leak.length for leak in find_leaks(public, original, exceptions)] == [40]
