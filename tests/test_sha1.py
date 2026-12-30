"""The SHA-1 of the ports, which stands in for UnRAR's when the game checks its saved games."""

import hashlib
import shutil
import subprocess

import pytest

from modtools.inputs import public_root

PORT = public_root() / "port"
pytestmark = pytest.mark.skipif(shutil.which("c++") is None, reason="no C++ compiler")
MAIN = """
#include <cstdio>
#include <vector>
#include <unrar/rar.hpp>
int main ()
{
    std::vector<unsigned char> data;
    for ( int c; ( c = getchar () ) != EOF; ) data.push_back ( (unsigned char) c );
    hash_context c;
    hash_initial ( &c );
    size_t half = data.size () / 3;  // in two parts, as the game reads a file
    hash_process ( &c, data.data (), half, false );
    hash_process ( &c, data.data () + half, data.size () - half, false );
    uint32 result [HW];
    hash_final ( &c, result, false );
    for ( uint32 part : result ) printf ( "%08x", part );
}
"""


@pytest.fixture(scope="module")
def tool(tmp_path_factory):
    folder = tmp_path_factory.mktemp("sha1")
    (folder / "main.cpp").write_text(MAIN)
    command = ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined"]
    command += [f"-I{PORT / 'compat/hash'}", folder / "main.cpp", PORT / "common/sha1.cpp"]
    subprocess.run([*command, "-o", folder / "sha1"], check=True)
    return folder / "sha1"


@pytest.mark.parametrize("size", [0, 1, 55, 56, 63, 64, 65, 119, 120, 128, 100000])
def test_sum_is_that_of_sha1(tool, size):
    data = bytes(i * 7 % 251 for i in range(size))
    done = subprocess.run([tool], input=data, capture_output=True, check=True)
    assert done.stdout.decode() == hashlib.sha1(data).hexdigest()
