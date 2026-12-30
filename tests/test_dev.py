"""The commands of ./dev, with a small source instead of Uplink's."""

import plistlib
import shutil
import subprocess

import pytest

from modtools import dev, inputs
from modtools.build import BuildError
from modtools.export import ExportError, export_commits
from modtools.inputs import BASE, InputError, write_manifest
from tests.test_export import ORIGINAL, commit, contents, git, new_repo, write

NEW = b"int written_here;\n"


@pytest.fixture
def at(tmp_path, monkeypatch):
    """A clone called mod, with the source already there."""
    root = new_repo(tmp_path / "mod")
    monkeypatch.setattr(inputs, "public_root", lambda: root)
    write(root / "work" / BASE, ORIGINAL)
    (root / "manifests").mkdir()
    write_manifest(root / "work" / BASE, root / inputs.BASE_MANIFEST)
    commit(root, "Start", {".gitignore": b"/work/\n/game\n", "leak-exceptions.txt": b""})
    monkeypatch.setattr(dev, "checkout", lambda *args: None)
    monkeypatch.setattr(dev, "libraries", lambda folder: None)
    monkeypatch.setattr(inputs, "OTHERS", {})
    return dev.Folder()


def test_a_clone_keeps_everything_in_work(tmp_path, monkeypatch):
    monkeypatch.setattr(inputs, "public_root", lambda: tmp_path / "any name")
    assert inputs.workspace() == tmp_path / "any name/work"
    monkeypatch.setattr(inputs, "public_root", lambda: tmp_path / "public")
    assert inputs.workspace() == tmp_path


def test_setup_puts_the_source_into_game(at):
    dev.setup(at)
    assert contents(at.root / "game") == ORIGINAL
    assert git(at.root, "status", "--porcelain") == ""
    dev.setup(at)  # again changes nothing


def test_the_source_can_come_from_another_address(at, monkeypatch):
    asked = []
    monkeypatch.setattr(dev, "checkout", lambda address, *rest: asked.append(address))
    dev.setup(at, "https://example.invalid/uplink.git")
    assert asked == ["https://example.invalid/uplink.git", dev.CRISSCROSS]


def app(folder, name, text):
    """An application with that identifier, and a text inside."""
    contents = folder / "Uplink Reconnected.app/Contents"
    contents.mkdir(parents=True)
    (contents / "Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier": name}))
    (contents / "text").write_text(text)
    return contents / "text"


def test_install_puts_the_mac_version_into_the_applications(at, tmp_path, monkeypatch):
    built, applications = tmp_path / "built", tmp_path / "Applications"
    app(built, "local.uplinkreconnected.launcher", "new")
    monkeypatch.setattr(dev.platform, "system", lambda: "Darwin")
    monkeypatch.setattr(dev, "build", lambda at: built)
    text = applications / "Uplink Reconnected.app/Contents/text"
    assert dev.install(at, applications) == applications / "Uplink Reconnected.app"
    assert text.read_text() == "new"
    # An older one is replaced, and nothing is left beside it
    text.write_text("old")
    dev.install(at, applications)
    assert text.read_text() == "new" and [p.name for p in applications.iterdir()] == ["Uplink Reconnected.app"]


def test_install_leaves_other_programs_alone(at, tmp_path, monkeypatch):
    app(tmp_path / "built", "local.uplinkreconnected.launcher", "new")
    text = app(tmp_path / "Applications", "com.example.other", "theirs")
    monkeypatch.setattr(dev.platform, "system", lambda: "Darwin")
    monkeypatch.setattr(dev, "build", lambda at: tmp_path / "built")
    with pytest.raises(BuildError, match="another program"):
        dev.install(at, tmp_path / "Applications")
    assert text.read_text() == "theirs"


def test_install_is_only_for_the_mac(at, tmp_path, monkeypatch):
    monkeypatch.setattr(dev.platform, "system", lambda: "Linux")
    with pytest.raises(BuildError, match="Mac"):
        dev.install(at, tmp_path)


def test_save_writes_patches_and_update_brings_them_back(at):
    dev.setup(at)
    change = ORIGINAL["uplink/src/a.cpp"].replace(b"first", b"second")
    write(at.game, {"uplink/src/a.cpp": change, "uplink/src/new.cpp": NEW})
    (at.game / "uplink/src/gone.cpp").unlink()
    dev.save(at)
    assert (at.root / "src/uplink/src/new.cpp").read_bytes() == NEW
    assert (at.root / "patches/DELETED").read_text() == "uplink/src/gone.cpp\n"
    patch = (at.root / "patches/uplink/src/a.cpp.patch").read_bytes()
    assert b"second" in patch and b"last" not in patch
    after = contents(at.game)

    git(at.root, "stash", "-u", "-q")
    dev.update(at)
    assert contents(at.game) == ORIGINAL
    git(at.root, "stash", "pop", "-q")
    dev.update(at)
    assert contents(at.game) == after


def test_save_refuses_text_of_uplink(at):
    dev.setup(at)
    write(at.game, {"uplink/src/copy.cpp": ORIGINAL["lib/long name.h"]})
    with pytest.raises(InputError, match="copy.cpp"):
        dev.save(at)
    assert not (at.root / "src").exists()


def test_update_keeps_work_that_is_not_saved(at):
    dev.setup(at)
    write(at.game, {"uplink/src/new.cpp": NEW})
    with pytest.raises(InputError, match="not saved"):
        dev.update(at)
    assert (at.game / "uplink/src/new.cpp").read_bytes() == NEW


def test_links_to_other_files_are_refused(at, tmp_path):
    """A pull request must not bring a file of this computer into the game or into a patch."""
    dev.setup(at)
    (tmp_path / "secret").write_bytes(NEW)
    write(tmp_path, {"elsewhere/secret": NEW})
    link = at.game / "uplink/src/link.cpp"
    link.symlink_to(tmp_path / "secret")
    with pytest.raises(InputError, match="link.cpp"):
        dev.save(at)
    link.unlink()
    for name in ("src/uplink/src/link.cpp", "patches/link", "src", "patches"):
        (at.root / name).parent.mkdir(parents=True, exist_ok=True)
        if (at.root / name).is_dir():
            shutil.rmtree(at.root / name)
        (at.root / name).symlink_to(tmp_path / "elsewhere")
        with pytest.raises(ExportError, match=f"{name}: is a link"):
            dev.update(at)
        (at.root / name).unlink()


def test_the_hook_is_a_copy_that_a_branch_cannot_change(at):
    write(at.root, {"hooks/pre-commit": b"#!/bin/sh\nexit 0\n", "hooks/post-checkout": b"#!/bin/sh\n"})
    hooks = at.root / ".git/hooks"
    dev.setup(at)
    assert (hooks / "pre-commit").read_bytes() == b"#!/bin/sh\nexit 0\n"
    assert (hooks / "pre-commit").stat().st_mode & 0o100
    assert not (hooks / "post-checkout").exists()
    assert "core.hookspath" not in git(at.root, "config", "--list").lower()
    (hooks / "pre-commit").write_bytes(b"own")
    dev.setup(at)
    assert (hooks / "pre-commit").read_bytes() == b"own"


def test_the_hook_never_goes_into_a_folder_for_all_projects(at, tmp_path):
    write(at.root, {"hooks/pre-commit": b"#!/bin/sh\n"})
    git(at.root, "config", "core.hooksPath", str(tmp_path / "everywhere"))
    dev.setup(at)
    assert not (tmp_path / "everywhere").exists()


def test_save_refuses_private_words(at, monkeypatch):
    dev.setup(at)
    monkeypatch.setattr(dev.leakcheck, "private_words", lambda: ["/home/somebody"])
    write(at.game, {"uplink/src/new.cpp": b"// see /home/somebody/notes\n"})
    with pytest.raises(InputError, match="new.cpp, line 1"):
        dev.save(at)
    assert not (at.root / "src").exists()


def test_equal_files_keep_their_date(at):
    dev.setup(at)
    before = (at.game / "uplink/src/a.cpp").stat().st_mtime_ns
    write(at.root, {"src/uplink/src/new.cpp": NEW})
    dev.update(at)
    assert (at.game / "uplink/src/new.cpp").exists()
    assert (at.game / "uplink/src/a.cpp").stat().st_mtime_ns == before


def test_a_pull_request_reaches_the_private_history(tmp_path, monkeypatch):
    """The maintainer has the two repositories side by side. Their next export keeps the change."""
    write(tmp_path / BASE, ORIGINAL)
    (tmp_path / "private").mkdir()
    private = new_repo(tmp_path / "private/uplink")
    commit(private, "Import", ORIGINAL)
    public = new_repo(tmp_path / "public")
    (public / "manifests").mkdir()
    write_manifest(tmp_path / BASE, public / inputs.BASE_MANIFEST)
    commit(public, "Start", {"src/uplink/src/new.cpp": NEW, "leak-exceptions.txt": b""})
    monkeypatch.setattr(inputs, "public_root", lambda: public)
    dev.update(dev.Folder())
    assert (private / "uplink/src/new.cpp").read_bytes() == NEW
    commit(private, "Go on", {"uplink/src/more.cpp": b"int more;\n"})
    with pytest.raises(InputError, match="not exported"):
        dev.update(dev.Folder())
    assert len(export_commits(private, public, tmp_path / BASE)) == 1
    assert (public / "src/uplink/src/new.cpp").read_bytes() == NEW


def test_only_some_folders_of_one_commit_are_fetched(tmp_path):
    there = new_repo(tmp_path / "there")
    commit(there, "Old", {"lib/a.h": b"old", "data/big.dat": b"big"})
    old = git(there, "rev-parse", "HEAD").strip()
    commit(there, "New", {"lib/a.h": b"new"})
    git(there, "config", "uploadpack.allowAnySHA1InWant", "true")
    git(there, "config", "uploadpack.allowFilter", "true")
    dev.checkout(f"file://{there}", old, tmp_path / "here/tree", ("/lib/",))
    assert contents(tmp_path / "here/tree") == {"lib/a.h": b"old"}


def test_a_changed_library_is_refused(tmp_path, monkeypatch):
    (tmp_path / "zlib.tar.gz").write_bytes(b"something else")
    monkeypatch.setattr(dev, "LIBRARIES", {"zlib-1.2.8.tar.gz": ((tmp_path / "zlib.tar.gz").as_uri(),)})
    monkeypatch.setattr(dev.download, "PAUSE", 0)
    with pytest.raises(InputError, match="not the expected version"):
        dev.libraries(tmp_path / "lib")
    assert not list((tmp_path / "lib").iterdir())


def test_the_mac_version_needs_a_mac(at, monkeypatch):
    monkeypatch.setattr(dev.platform, "system", lambda: "Linux")
    with pytest.raises(BuildError, match="on a Mac"):
        dev.build(at, "mac")


def test_help_names_every_command():
    done = subprocess.run([inputs.public_root() / "dev"], capture_output=True, text=True)
    assert done.returncode == 0
    for name in ("play", "setup", "build", "pack", "save", "update", "test"):
        assert f"\n  {name}" in done.stdout
