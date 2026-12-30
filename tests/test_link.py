import os

import pytest
from elftools.elf.elffile import ELFFile

from modtools.export import apply_tree
from modtools.inputs import BASE, public_root, workspace
from modtools.link import link_tree

pytestmark = [pytest.mark.container, pytest.mark.inputs]


def functions(program):
    with open(program, "rb") as f:
        symbols = ELFFile(f).get_section_by_name(".symtab").iter_symbols()
        return sorted((s.name, s["st_size"]) for s in symbols if s["st_info"]["type"] == "STT_FUNC")


def test_published_patches_link_the_same_program(tmp_path):
    apply_tree(workspace() / BASE, public_root(), tmp_path / "tree")
    link_tree(workspace(), tmp_path / "tree", tmp_path / "published")
    link_tree(workspace(), workspace() / "private/uplink", tmp_path / "private")
    assert os.access(tmp_path / "published", os.X_OK)
    published = functions(tmp_path / "published")
    assert published == functions(tmp_path / "private")
    assert any("RunUplink" in name for name, _ in published)
