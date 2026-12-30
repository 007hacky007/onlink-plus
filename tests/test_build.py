import subprocess
import sys

import pytest

from modtools import build
from modtools.build import BuildError, Job, compile_batch, compile_file, run_in_container

pytestmark = pytest.mark.container


@pytest.fixture
def tree(tmp_path):
    root = tmp_path / "tree"
    (root / "app").mkdir(parents=True)
    (root / "app/unit.cpp").write_text(
        '#include "shape.h"\nconst char *where() { return __FILE__; }\nint sides() { return SIDES; }\n'
    )
    (tmp_path / "headers").mkdir()
    (tmp_path / "headers/shape.h").write_text("#define SIDES 6\n")
    return root


def test_compiler_identity(tree):
    assert "7.4.0-1ubuntu1~18.04.1" in run_in_container(tree, ["g++-7", "--version"])


def test_compiles_with_headers_from_outside_the_tree(tree, tmp_path):
    out = tmp_path / "out/unit.o"
    compile_file(tree, "app/unit.cpp", ["-O2"], [str(tmp_path / "headers")], out)
    assert b"app/unit.cpp\0" in out.read_bytes()


def test_include_inside_the_tree_is_relative(tree, tmp_path):
    (tree / "app/shape.h").write_text("#define SIDES 7\n")
    out = compile_file(tree, "app/unit.cpp", ["-O2"], ["app"], tmp_path / "unit.o")
    assert out.is_file()


def test_compile_reports_errors(tree, tmp_path):
    (tree / "app/bad.cpp").write_text("int f( { return 1; }\n")
    with pytest.raises(BuildError, match="error:"):
        compile_file(tree, "app/bad.cpp", [], [], tmp_path / "bad.o")
    assert not (tmp_path / "bad.o").exists()


def test_the_compiler_puts_always_the_same_date(tree):
    source = "echo '__DATE__ __TIME__' | g++-7 -E -P -x c++ -"
    assert run_in_container(tree, ["sh", "-c", source]).split("\n")[0] == '"Dec 30 2026" "00:00:00"'


def test_container_has_no_network(tree):
    routes = run_in_container(tree, ["cat", "/proc/net/route"]).splitlines()
    assert routes[0].startswith("Iface") and routes[1:] == []


def test_tree_is_read_only(tree):
    with pytest.raises(BuildError, match="Read-only"):
        run_in_container(tree, ["touch", "/tree/app/new"])
    assert not (tree / "app/new").exists()


def test_missing_image_is_explained(tree, monkeypatch):
    monkeypatch.setattr("modtools.build.IMAGE", "no-such-image")
    with pytest.raises(BuildError, match="docker build"):
        run_in_container(tree, ["true"])


def test_batch_reports_each_job_separately(tree, tmp_path):
    (tree / "app/bad.cpp").write_text("int f( { return 1; }\n")
    (tree / "app/good.cpp").write_text("int good() { return 1; }\n")
    outs = [tmp_path / "o" / name for name in ("1.o", "2.o", "3.o")]
    jobs = [
        Job("app/good.cpp", ("-O2",), outs[0]),
        Job("app/bad.cpp", (), outs[1]),
        Job("app/good.cpp", ("-DNAME=a b",), outs[2]),
    ]
    errors = compile_batch(tree, jobs, [])
    assert [bool(e) for e in errors] == [False, True, False]
    assert [o.exists() for o in outs] == [True, False, True]


@pytest.mark.container
def test_mount_inside_a_directory_keeps_its_siblings(tmp_path):
    for name in ("tree/a/b/old.h", "tree/a/c/kept.h", "tree/a/top.h", "tree/z.h", "other/new.h"):
        (tmp_path / name).parent.mkdir(parents=True, exist_ok=True)
        (tmp_path / name).write_text(name)
    command = ["bash", "-c", "cd /tree; find . -type f | sort"]
    shown = run_in_container(tmp_path / "tree", command, {"/tree/a/b": tmp_path / "other"})
    assert shown.split() == ["./a/b/new.h", "./a/c/kept.h", "./a/top.h", "./z.h"]


@pytest.mark.parametrize("count, cleared", [(build.MANY_FILES, 0), (build.MANY_FILES + 1, 1)])
def test_files_are_released_once_a_minute_when_many_are_open(tmp_path, monkeypatch, count, cleared):
    commands = []

    def started(command, **kwargs):
        commands.append(command)
        return subprocess.CompletedProcess(command, 0, f"{count}\n", "")

    monkeypatch.setattr(sys, "platform", "darwin")
    monkeypatch.setattr("tempfile.tempdir", str(tmp_path))
    monkeypatch.setattr(subprocess, "run", started)
    build.release_files()
    build.release_files()
    clearing = [command for command in commands if command[0] == "docker"]
    assert len(clearing) == cleared
    assert not any("-v" in command for command in clearing)


@pytest.mark.parametrize("left, refused", [(150000, False), (150001, True)])
def test_no_container_starts_when_too_many_files_stay_open(tmp_path, monkeypatch, left, refused):
    (tmp_path / "modtools-released-files").touch()  # just asked Docker, so no second time
    monkeypatch.setattr(sys, "platform", "darwin")
    monkeypatch.setattr("tempfile.tempdir", str(tmp_path))
    monkeypatch.setattr(build, "open_files", lambda: left)
    if refused:
        with pytest.raises(BuildError, match="150001 files"):
            build.release_files()
    else:
        build.release_files()


@pytest.mark.skipif(sys.platform != "darwin", reason="only Docker Desktop keeps files open")
def test_docker_lets_go_of_the_files_it_read(tree, tmp_path, monkeypatch):
    many = 4000
    for n in range(many):
        (tree / f"{n}.h").touch()
    run_in_container(tree, ["bash", "-c", "cat /tree/*.h"])
    before = build.open_files()
    monkeypatch.setattr("tempfile.tempdir", str(tmp_path))
    monkeypatch.setattr(build, "MANY_FILES", 0)
    build.release_files()
    assert build.open_files() < before - many / 2
