import subprocess
from pathlib import Path

import pytest

from modtools.inputs import workspace

FULL_SOURCE = workspace() / "private/uplink"
FIXTURES = Path(__file__).parent / "fixtures"


def pytest_collection_modifyitems(items):
    """Without the full source in private/uplink, the tests that build it are left out."""
    if FULL_SOURCE.exists():
        return
    for item in items:
        if "private/uplink" in Path(item.fspath).read_text(encoding="utf-8"):
            if item.get_closest_marker("container"):
                item.add_marker(pytest.mark.skip(reason="needs the full source in private/uplink"))


@pytest.fixture
def build(tmp_path):
    """Compile a fixture for x86-64 Linux and return the object file."""
    count = 0

    def compile_fixture(source, *flags):
        nonlocal count
        count += 1
        out = tmp_path / f"{count}.o"
        command = ["clang++", "--target=x86_64-linux-gnu", "-c", "-O2", *flags]
        subprocess.run([*command, str(FIXTURES / source), "-o", str(out)], check=True)
        return out

    def write(name, text):
        (tmp_path / name).write_text(text)
        return tmp_path / name

    compile_fixture.fixtures = FIXTURES
    compile_fixture.write = write
    return compile_fixture
