import os
import time

import pytest

from modtools.inputs import InputError, workspace
from modtools.objects import Cache, compile_tree, sources

FLAGS = ("-O2",)


@pytest.fixture
def tree(tmp_path):
    files = {
        "uplink/src/a.cpp": '#include "a.h"\n#include "part.h"\nint a() { return A + PART; }\n',
        "uplink/src/a.h": "#define A 1\n",
        "uplink/src/b.cpp": "const char *b() { return __FILE__; }\n",
        "lib/part/part.h": "#define PART 2\n",
        "lib/part/part.cpp": '#include "part.h"\nconst char *part() { return __FILE__; }\n',
    }
    for name, text in files.items():
        (tmp_path / "tree" / name).parent.mkdir(parents=True, exist_ok=True)
        (tmp_path / "tree" / name).write_text(text)
    return tmp_path / "tree"


@pytest.fixture
def cache(tmp_path):
    return Cache(tmp_path / "cache", image="test")


def build(cache, tree, flags=FLAGS):
    objects, errors = cache.build(tree, sources(tree, tmp(tree)), flags, [".", "{root}lib/part"], {})
    return {name: (path, path.stat().st_mtime_ns) for name, path in objects.items()}, errors


def tmp(tree):
    path = tree.parent / "excluded.txt"
    if not path.exists():
        path.write_text("# none\n")
    return path


@pytest.mark.container
def test_header_change_recompiles_only_its_users(tree, cache):
    before, errors = build(cache, tree)
    assert errors == {} and set(before) == {"uplink/src/a.cpp", "uplink/src/b.cpp", "lib/part/part.cpp"}
    (tree / "uplink/src/a.h").write_text("#define A 5\n")
    after, _ = build(cache, tree)
    assert after["uplink/src/a.cpp"] != before["uplink/src/a.cpp"]
    assert after["uplink/src/b.cpp"] == before["uplink/src/b.cpp"]
    (tree / "uplink/src/a.h").write_text("#define A 1\n")
    assert build(cache, tree)[0] == before


@pytest.mark.container
def test_change_of_flags_or_image_recompiles(tree, cache, tmp_path):
    before, _ = build(cache, tree)
    assert build(cache, tree, ("-O1",))[0]["uplink/src/b.cpp"] != before["uplink/src/b.cpp"]
    other = Cache(tmp_path / "cache", image="other")
    assert build(other, tree)[0]["uplink/src/b.cpp"] != before["uplink/src/b.cpp"]


@pytest.mark.container
def test_new_header_that_hides_another_recompiles(tree, cache):
    before, _ = build(cache, tree)
    (tree / "uplink/src/part.h").write_text("#define PART 9\n")
    assert build(cache, tree)[0]["uplink/src/a.cpp"] != before["uplink/src/a.cpp"]


@pytest.mark.container
def test_failed_file_is_reported_and_not_cached(tree, cache):
    (tree / "uplink/src/b.cpp").write_text("int b( {\n")
    for _ in range(2):
        objects, errors = build(cache, tree)
        assert set(errors) == {"uplink/src/b.cpp"} and "error" in errors["uplink/src/b.cpp"]
        assert "uplink/src/b.cpp" not in objects


@pytest.mark.container
def test_file_names_start_where_the_compiler_runs(tree, cache):
    objects, _ = build(cache, tree)
    data = objects["uplink/src/b.cpp"][0].read_bytes()
    assert b"b.cpp\0" in data and b"uplink/src/b.cpp\0" not in data
    data = objects["lib/part/part.cpp"][0].read_bytes()
    assert b"lib/part/part.cpp\0" in data and b"/lib/part/part.cpp\0" not in data


def test_excluded_file_is_left_out(tree):
    tmp(tree).write_text("# files\nuplink/src/b.cpp\tnot part of the Linux build\n")
    assert sources(tree, tmp(tree)) == ["lib/part/part.cpp", "uplink/src/a.cpp"]


def test_excluded_file_needs_a_reason(tree):
    tmp(tree).write_text("uplink/src/b.cpp\n")
    with pytest.raises(InputError, match="reason"):
        sources(tree, tmp(tree))


@pytest.mark.container
def test_a_library_can_appear_inside_the_tree(tree, cache, tmp_path):
    (tmp_path / "library").mkdir()
    (tmp_path / "library/x.h").write_text("inline const char *x() { return __FILE__; }\n")
    (tree / "extra").mkdir()
    (tree / "uplink/src/a.cpp").write_text('#include "x.h"\nconst char *a() { return x(); }\n')
    names, include = ["uplink/src/a.cpp"], ["{root}extra/library"]
    mounts = {"/tree/extra/library": tmp_path / "library"}
    objects, errors = cache.build(tree, names, FLAGS, include, mounts)
    assert errors == {}
    assert b"../../extra/library/x.h\0" in objects[names[0]].read_bytes()


@pytest.mark.container
def test_prune_keeps_objects_in_use(tree, cache):
    used, _ = build(cache, tree)
    unused, _ = build(cache, tree, ("-O1",))
    (cache.directory / "notes.txt").write_text("not an object\n")
    old = time.time() - 4 * 24 * 3600
    for path in cache.directory.iterdir():
        os.utime(path, (old, old))
    build(cache, tree)
    cache.prune()
    left = {path.name for path in cache.directory.iterdir()}
    assert {path.name for path, _ in used.values()} | {"notes.txt"} <= left
    assert not {path.name for path, _ in unused.values()} & left
    assert len([name for name in left if name.endswith(".json")]) == len(used)
    assert build(cache, tree)[0].keys() == used.keys()


def test_prune_copes_with_another_build_that_does_the_same(tmp_path, monkeypatch):
    for name in ("a.o", "b.o"):
        (tmp_path / name).write_text("")
        os.utime(tmp_path / name, (0, 0))
    entries = list(os.scandir(tmp_path))
    (tmp_path / "a.o").unlink()  # after both have listed it
    monkeypatch.setattr("modtools.objects.os.scandir", lambda _: entries)
    monkeypatch.setattr("modtools.objects.Path.is_file", lambda _: True)
    Cache(tmp_path, "image").prune()
    assert not (tmp_path / "b.o").exists()


def test_game_sources_leave_out_contrib(tmp_path):
    for name in ("lib/part/a.cpp", "uplink/src/b.cpp", "contrib/irclib/irc.cpp", "contrib/unrar/unrar.cpp"):
        (tmp_path / name).parent.mkdir(parents=True, exist_ok=True)
        (tmp_path / name).write_text("")
    (tmp_path / "excluded.txt").write_text("")
    found = sources(tmp_path, tmp_path / "excluded.txt")
    assert found == ["lib/part/a.cpp", "uplink/src/b.cpp"]


@pytest.mark.container
@pytest.mark.inputs
def test_a_version_for_players_is_compiled_with_its_switch(tree):
    text = "int b() {\n#ifdef MOD_PORT\n\treturn 1;\n#else\n\treturn 2;\n#endif\n}\n"
    (tree / "uplink/src/b.cpp").write_text(text)
    for_tests, _ = compile_tree(workspace(), tree)
    for_players, errors = compile_tree(workspace(), tree, port=True)
    assert errors == {} and set(for_players) == set(for_tests)
    changed = {name for name in for_tests if for_tests[name].read_bytes() != for_players[name].read_bytes()}
    assert changed == {"uplink/src/b.cpp"}


@pytest.mark.inputs
def test_the_switch_in_a_header_is_refused(tree):
    """Files that share it could disagree about it, because only some are compiled again."""
    (tree / "uplink/src/a.h").write_text("#ifdef MOD_PORT\n#define A 5\n#endif\n")
    with pytest.raises(InputError, match="uplink/src/a.h.*header"):
        compile_tree(workspace(), tree, port=True)


def test_object_that_another_build_deletes_meanwhile_is_built_again(tree, cache, monkeypatch):
    def compiled(folder, jobs, *_):
        for job in jobs:
            job.out.write_bytes(b"object")
            job.out.with_suffix(".d").write_text(f"{job.out.name}: {job.source}\n")
        return [""] * len(jobs)

    monkeypatch.setattr("modtools.objects.compile_batch", compiled)
    names = ["uplink/src/b.cpp"]
    (first,) = cache.build(tree, names, FLAGS, [], {})[0].values()
    mark = cache._used
    monkeypatch.setattr(cache, "_used", lambda *paths: (first.unlink(missing_ok=True), mark(*paths)))
    objects, errors = cache.build(tree, names, FLAGS, [], {})
    assert not errors and objects[names[0]].read_bytes() == b"object"


@pytest.mark.container
@pytest.mark.parametrize("changed", ["uplink/src/a.cpp", "uplink/src/a.h"])
def test_file_that_changes_while_it_is_compiled_is_not_kept(tree, cache, monkeypatch, changed):
    """Otherwise the object of the old text would pass for that of the new one from then on."""
    from modtools.objects import compile_batch

    def compiled(*args):
        results = compile_batch(*args)
        (tree / changed).write_text((tree / changed).read_text() + "// more\n")
        return results

    monkeypatch.setattr("modtools.objects.compile_batch", compiled)
    objects, errors = build(cache, tree)
    assert set(errors) == {"uplink/src/a.cpp"} and "changed while" in errors["uplink/src/a.cpp"]
    monkeypatch.undo()
    objects, errors = build(cache, tree)
    assert errors == {} and "uplink/src/a.cpp" in objects
