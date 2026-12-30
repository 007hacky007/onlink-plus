import pytest

from modtools.inputs import workspace
from modtools.libraries import LIBRARIES, Library, compile_libraries


@pytest.fixture
def tree(tmp_path):
    root = tmp_path / "tree/contrib/own"
    (root / "include").mkdir(parents=True)
    (root / "include/own.h").write_text("#define LIMIT 7\n")
    (root / "own.c").write_text('#include "own.h"\nint own(int x) { return x * TWO / LIMIT; }\n')
    return tmp_path / "tree"


def library(name="own", flags=("-O2", "-DTWO=2")):
    return Library(name, "{tree}/contrib/own", ("*.c",), flags, ("include",), "gcc-7")


@pytest.mark.container
@pytest.mark.inputs
def test_library_inside_the_tree_is_compiled(tree):
    objects, errors = compile_libraries(workspace(), tree, (library(),))
    assert errors == {} and list(objects) == ["contrib/own/own.c"]


@pytest.mark.container
@pytest.mark.inputs
def test_library_from_the_inputs_has_its_own_name_and_errors(tree):
    objects, errors = compile_libraries(workspace(), tree, (library("bad", ("-O2",)),))  # TWO is missing
    assert objects == {} and "TWO" in errors["contrib/own/own.c"]
    outside = Library("cc", "inputs/crisscross/source", ("ver*.cpp", "**/mutex.cpp"), (), ())
    assert list(outside.files(workspace(), tree)) == ["cc/version.cpp"] + [
        name for name in outside.files(workspace(), tree) if name.endswith("mutex.cpp")
    ]


@pytest.mark.skipif(not (workspace() / "private/uplink").exists(), reason="needs the full source")
def test_every_library_has_its_files():
    for library in LIBRARIES:
        assert library.files(workspace(), workspace() / "private/uplink"), library.name
