import hashlib
from collections import Counter

import pytest

from modtools.inputs import (
    BASE,
    OTHERS,
    InputError,
    manifest_path,
    other_texts,
    public_root,
    read_manifest,
    rest_files,
    tree_files,
    verify_inputs,
    workspace,
    write_manifest,
)


def test_manifest_round_trip(tmp_path):
    (tmp_path / "cd/uplink/src").mkdir(parents=True)
    (tmp_path / "cd/uplink/src/a b.cpp").write_bytes(b"x\r\n")
    write_manifest(tmp_path / "cd", tmp_path / "m")
    assert read_manifest(tmp_path / "m") == {
        "uplink/src/a b.cpp": hashlib.sha256(b"x\r\n").hexdigest()
    }


def test_manifest_covers_only_source_and_lib(tmp_path):
    for top in ("uplink/src", "lib", "contrib/zlib", "contrib/irclib/linux", "contrib/unrar"):
        (tmp_path / "cd" / top).mkdir(parents=True)
        (tmp_path / "cd" / top / "f").write_bytes(b"x")
    for name in ("unrar.cpp", "unrar.h", "unrar.dev"):
        (tmp_path / "cd/contrib/unrar" / name).write_bytes(b"x")
    write_manifest(tmp_path / "cd", tmp_path / "m")
    assert list(read_manifest(tmp_path / "m")) == [
        *("contrib/irclib/linux/f", "contrib/unrar/unrar.cpp", "contrib/unrar/unrar.h"),
        *("lib/f", "uplink/src/f"),
    ]


def test_other_trees_can_be_listed(tmp_path):
    (tmp_path / "source").mkdir()
    (tmp_path / "source/f").write_bytes(b"x")
    assert tree_files(tmp_path) == [] and tree_files(tmp_path, ("lib", "source")) == ["source/f"]


def test_rest_has_the_text_files_outside_the_game_and_libraries(tmp_path):
    names = ("tools/a.cpp", "contrib/zlib/b.c", "contrib/irclib/c.cpp", "lib/d.cpp", "uplink/src/e.cpp")
    for name in (*names, "docs/f.txt", ".git/g"):
        (tmp_path / name).parent.mkdir(parents=True, exist_ok=True)
        (tmp_path / name).write_bytes(b"x")
    (tmp_path / "docs/h.jpg").write_bytes(b"x\0y")
    assert rest_files(tmp_path) == ["docs/f.txt", "tools/a.cpp"]


def test_verify_names_the_wrong_file(tmp_path):
    (tmp_path / "inputs/onlink").mkdir(parents=True)
    (tmp_path / "inputs/onlink/onlink").write_bytes(b"not the binary")
    with pytest.raises(InputError, match="inputs/onlink/onlink"):
        verify_inputs(tmp_path)


def test_library_archives_are_checked_when_present(tmp_path, monkeypatch):
    monkeypatch.setattr("modtools.inputs.PINNED", {})
    monkeypatch.setattr("modtools.inputs.OTHERS", {})
    monkeypatch.setattr("modtools.inputs.public_root", lambda: tmp_path)
    (tmp_path / "manifests").mkdir()
    (tmp_path / "manifests/uplink-1.55.sha256").write_text("")
    (tmp_path / "manifests/libraries.sha256").write_text(f"{'0' * 64}  zip-1.0.tar.gz\n")
    verify_inputs(tmp_path)
    (tmp_path / "inputs/lib").mkdir(parents=True)
    with pytest.raises(InputError, match="zip-1.0.tar.gz: missing"):
        verify_inputs(tmp_path)
    (tmp_path / "inputs/lib/zip-1.0.tar.gz").write_bytes(b"x")
    with pytest.raises(InputError, match="zip-1.0.tar.gz: not the expected version"):
        verify_inputs(tmp_path)


def test_the_older_version_is_only_needed_for_the_leak_check(tmp_path, monkeypatch):
    (tmp_path / BASE / "lib").mkdir(parents=True)
    (tmp_path / BASE / "lib/f").write_bytes(b"x")
    monkeypatch.setattr("modtools.inputs.PINNED", {})
    monkeypatch.setattr("modtools.inputs.public_root", lambda: tmp_path)
    (tmp_path / "manifests").mkdir()
    write_manifest(tmp_path / BASE, tmp_path / "manifests/uplink-1.55.sha256")
    (tmp_path / "manifests/uplink-1.55-rest.sha256").write_text("")
    (tmp_path / "manifests/devcd-1.31.sha256").write_text(f"{'0' * 64}  source/f\n")
    verify_inputs(tmp_path)
    (tmp_path / OTHERS["1.31"][0]).mkdir(parents=True)
    with pytest.raises(InputError, match="source/f"):
        verify_inputs(tmp_path)


@pytest.mark.inputs
@pytest.mark.skipif(not (workspace() / "inputs/cd").exists(), reason="needs the original files")
def test_all_original_text_is_known_to_the_leak_check():
    known = {BASE: set(read_manifest(manifest_path()))}
    for tree, manifest in OTHERS.values():
        known.setdefault(tree, set()).update(read_manifest(public_root() / manifest))
    for tree in (BASE, "inputs/cd"):
        assert set(rest_files(workspace() / tree)) <= known[tree]


@pytest.mark.inputs
@pytest.mark.skipif(not (workspace() / "inputs/cd").exists(), reason="needs the original files")
def test_real_inputs():
    verify_inputs(workspace())
    assert len(tree_files(workspace() / BASE)) == 513
    texts = other_texts(workspace(), workspace() / "public")
    assert Counter(name.split(":")[0] for name in texts) == {
        "1.31": 477,
        "1.31 rest": 38,
        "1.55": 62,
        "stormchild": 207,
    }
