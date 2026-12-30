import hashlib

import pytest

from modtools.patchfmt import (
    Copy,
    PatchError,
    added_lines,
    apply_patch,
    make_patch,
    parse_patch,
    patch_path,
)

CASES = [
    (b"a\r\nb\r\nc", b"a\r\nX\r\nc"),
    (b"a\nb\r\nc\n", b"a\nb\r\n"),
    (b"", b"x"),
    (b"a\n", b""),
    (b"\xe9\r\n", b"\xe9\r\n\xff\r\n"),
    (b"a\nb", b"a\nb\n"),
    (b"+a\n@@ 1\n", b"@@ 1\n+b\n"),
    (b"a\n", b"\\ no newline\nb"),
    (b"a\rb\x0cc\n", b"a\rb\x0cd\n"),
]


@pytest.mark.parametrize("old,new", CASES)
def test_round_trip(old, new):
    assert apply_patch(make_patch("uplink/src/x.cpp", old, new), old) == new


def test_removed_text_is_absent():
    p = make_patch("uplink/src/x.cpp", b"keep\nsecret_old\nkeep2\n", b"keep\nfresh\nkeep2\n")
    assert b"secret_old" not in p and b"keep" not in p and b"+fresh\n" in p


def test_names_enclosing_function():
    old = b"void Foo::Bar ( int hidden )\n{\n\tone;\n}\n"
    p = make_patch("uplink/src/x.cpp", old, old.replace(b"one", b"two"))
    assert b"@@ 3 1 1 Foo::Bar\n" in p and b"hidden" not in p


def test_change_between_functions_has_no_name():
    old = b"void Foo::Bar ()\n{\n}\n\nint after;\n"
    p = make_patch("uplink/src/x.cpp", old, old.replace(b"after", b"later"))
    assert b"@@ 5 1 1 -\n" in p


def test_wrong_base_is_refused():
    with pytest.raises(PatchError, match="uplink/src/x.cpp"):
        apply_patch(make_patch("uplink/src/x.cpp", b"a\n", b"b\n"), b"a\r\n")


def test_edited_patch_is_refused():
    p = make_patch("uplink/src/x.cpp", b"a\n", b"b\n").replace(b"+b\n", b"+c\n")
    with pytest.raises(PatchError, match="uplink/src/x.cpp"):
        apply_patch(p, b"a\n")


def test_reads_path_and_added_lines():
    p = make_patch("uplink/src/a b.cpp", b"1\n2\n3\n", b"x\n2\ny")
    assert patch_path(p) == "uplink/src/a b.cpp"
    assert added_lines(p) == [b"x\n", b"y"]


def test_malformed_patch_is_refused():
    with pytest.raises(PatchError):
        patch_path(b"--- a/file\n+++ b/file\n")


def test_names_constructor_without_return_type():
    old = b"Foo::Foo ()\n{\n\tone;\n}\n"
    assert b"@@ 3 1 1 Foo::Foo\n" in make_patch(
        "uplink/src/x.cpp", old, old.replace(b"one", b"two")
    )


def table(first, last, end="\r\n"):
    return "".join(f'\t"row {n}", {n},{end}' for n in range(first, last)).encode()


OLD = b"int Sizes [] = {\r\n" + table(0, 20) + b"};\r\n"


def hunks(old, new):
    return [(h.start, h.deleted, h.added) for h in parse_patch(make_patch("a.cpp", old, new)).hunks]


def test_moved_passage_becomes_a_copy():
    new = OLD + b"int Other [] = {\r\n" + table(5, 9) + b"\tlast,\r\n" + table(2, 5) + b"};\r\n"
    assert hunks(OLD, new) == [
        (
            23,
            0,
            [b"int Other [] = {\r\n", Copy(7, 4), b"\tlast,\r\n", *split(table(2, 5)), b"};\r\n"],
        )
    ]


def split(data):
    return data.splitlines(keepends=True)


def test_longest_run_wins_then_the_first():
    old = b"".join([table(0, 4, "\n"), b"x\n", table(0, 6, "\n"), b"y\n", table(0, 6, "\n")])
    assert hunks(old, old + b"new = 1;\n" + table(0, 6, "\n")) == [
        (19, 0, [b"new = 1;\n", Copy(6, 6)])
    ]


def test_rest_of_an_overlapping_run_is_used():
    old = table(0, 12, "\n") + b"x = 1;\n" + table(7, 9, "\n") + b"y = 1;\nz = 1;\nw = 1;\nv = 1;\n"
    extra = b"new = 1;\n" + table(0, 9, "\n") + b"y = 1;\nz = 1;\nw = 1;\nv = 1;\n"
    (hunk,) = hunks(old, old + extra)
    assert hunk[2] == [b"new = 1;\n", Copy(1, 9), Copy(16, 4)]


@pytest.mark.parametrize("end", [b"\r\n", b"\n"])
def test_copy_gives_back_the_exact_bytes(end):
    old = b"first;" + end + b"\tline two;\r\nline three;\nline four;\r\nline five;"
    new = b"changed = 1;\n" + old
    patch = make_patch("a.cpp", old + b"\nmore", new)
    assert apply_patch(patch, old + b"\nmore") == new
    base, moved = b"x = 1;\n" + old, old + b"\nx = 2;\n" + old
    patch = make_patch("a.cpp", base, moved)
    assert b"\n=2 4\n" in patch and apply_patch(patch, base) == moved
    head = b"uplink-patch 2\nfile a.cpp\nbase-sha256 %s\nresult-sha256 %s\n"
    digests = (hashlib.sha256(data).hexdigest().encode() for data in (old, old + old[-10:]))
    with pytest.raises(PatchError):  # the last line has no end, so nothing can follow it
        apply_patch(head % tuple(digests) + b"@@ 1 0 1 -\n=2 4\n", old)
    digests = (hashlib.sha256(data).hexdigest().encode() for data in (old, old[6 + len(end) :]))
    assert apply_patch(head % tuple(digests) + b"@@ 1 5 1 -\n=2 4\n", old) == old[6 + len(end) :]


def test_patch_without_copies_stays_version_1():
    patch = make_patch("a.cpp", b"a\nb\n", b"a\nc\n" + b"}\n" * 9)
    assert patch.startswith(b"uplink-patch 1\n") and b"\n=" not in patch
    short = OLD + b"int Other [] = {\r\n" + table(5, 8) + b"};\r\n"
    assert make_patch("a.cpp", OLD, short).startswith(b"uplink-patch 1\n")


def test_version_1_patches_still_apply():
    old, new = b"a\nb\n", b"a\n=1 1\n"
    patch = b"uplink-patch 1\nfile a.cpp\nbase-sha256 " + hashlib.sha256(old).hexdigest().encode()
    patch += b"\nresult-sha256 " + hashlib.sha256(new).hexdigest().encode()
    assert apply_patch(patch + b"\n@@ 2 1 1 -\n+=1 1\n", old) == new
    with pytest.raises(PatchError, match="a.cpp"):  # copies need version 2
        apply_patch(patch + b"\n@@ 2 1 1 -\n=1 1\n", old)


@pytest.mark.parametrize("line", [b"=20 9", b"=0 4", b"=99 1", b"=7 0"])
def test_copy_outside_the_original_is_refused(line):
    new = OLD + b"int Other;\r\n" + table(5, 9)
    patch = make_patch("a.cpp", OLD, new)
    assert b"\n=7 4\n" in patch
    with pytest.raises(PatchError, match="a.cpp.*(outside|copy)"):
        apply_patch(patch.replace(b"\n=7 4\n", b"\n" + line + b"\n"), OLD)


def test_copied_lines_are_not_in_the_patch():
    patch = make_patch("a.cpp", OLD, OLD + b"int Other;\r\n" + table(5, 9))
    assert b"row" not in patch
    assert added_lines(patch) == [b"int Other;\r\n"]


def test_short_passage_with_a_long_text_becomes_a_copy():
    text = b'"TYPE: some.Type\\n"\n"Explains in one long sentence what the thing for sale does",\n'
    old = b"int a;\n" + text + b"int b;\n"
    assert hunks(old, old + b"int c;\n" + text) == [(5, 0, [b"int c;\n", Copy(2, 2)])]
    alone = text.splitlines(keepends=True)[1]
    assert hunks(old, old + b"int c;\n" + alone) == [(5, 0, [b"int c;\n", alone])]


FAR = (
    b"int Far [] = {\r\n" + b"".join(b'\t"far %d", %d,\r\n' % (n, n) for n in range(12)) + b"};\r\n"
)
FROM = {"lib/long name.h": FAR}


def test_copy_from_another_original():
    new = OLD + b"int Other;\r\n" + b"".join(split(FAR)[2:8])
    patch = make_patch("a.cpp", OLD, new, FROM)
    assert patch.startswith(b"uplink-patch 3\n") and b"\n=3 6 lib/long name.h\n" in patch
    assert b"far" not in patch and added_lines(patch) == [b"int Other;\r\n"]
    assert parse_patch(patch).hunks[0].added[-1] == Copy(3, 6, "lib/long name.h")
    assert apply_patch(patch, OLD, FROM) == new


def test_file_that_moved_repeats_not_even_one_line():
    new = b"int Other;\r\n" + split(FAR)[3] + b"int more;\r\n" + split(FAR)[5]
    patch = make_patch("new.cpp", b"", new, FROM)
    assert b"far" not in patch and b"\n=4 1 lib/long name.h\n" in patch
    assert apply_patch(patch, b"", FROM) == new


def test_own_original_wins_over_another():
    both = {"b.cpp": OLD + b"int more;\r\n", **FROM}
    new = OLD + b"int Other;\r\n" + table(5, 9) + FAR
    patch = make_patch("a.cpp", OLD, new, both)
    assert b"\n=7 4\n=1 14 lib/long name.h\n" in patch
    assert apply_patch(patch, OLD, both) == new


def test_patches_without_other_copies_keep_their_version():
    for new in (OLD + b"int c;\r\n", OLD + b"int Other;\r\n" + table(5, 9)):
        assert make_patch("a.cpp", OLD, new, FROM) == make_patch("a.cpp", OLD, new)


@pytest.mark.parametrize("others", [{}, None, {"b.cpp": FAR}])
def test_copy_from_an_unknown_file_is_refused(others):
    patch = make_patch("a.cpp", b"", FAR, FROM)
    with pytest.raises(PatchError, match="a.cpp.*lib/long name.h"):
        apply_patch(patch, b"", others)


@pytest.mark.parametrize("line", [b"=9 9", b"=0 4", b"=99 1", b"=7 0"])
def test_copy_outside_the_other_original_is_refused(line):
    patch = make_patch("a.cpp", b"", FAR, FROM)
    assert b"\n=1 14 lib" in patch
    with pytest.raises(PatchError, match="a.cpp.*outside.*lib/long name.h"):
        apply_patch(patch.replace(b"=1 14", line), b"", FROM)


def test_changed_other_original_is_refused():
    patch = make_patch("a.cpp", b"", FAR, FROM)
    with pytest.raises(PatchError, match="hash"):
        apply_patch(patch, b"", {"lib/long name.h": FAR.replace(b"far 3", b"far x")})


def test_version_2_patches_have_no_other_original():
    patch = make_patch("a.cpp", b"", FAR, FROM).replace(b"uplink-patch 3", b"uplink-patch 2")
    with pytest.raises(PatchError, match="a.cpp"):
        apply_patch(patch, b"", FROM)
