# Patches, checks and pull requests

To play or to change the game, the [README](../README.md) is enough. This text is for people who
look after the project.

## Patch format

Files in `patches/` are not ordinary diffs. Each one names the original file and its hash, followed
by hunks:

    @@ <start line> <lines removed> <entries> <enclosing function or ->
    +<new line>
    =<first line> <count>

The text of removed lines is never included. When a longer passage of the original also stands in
another place of the new file, the patch does not repeat it. A `=` line says which lines of the same
original file to copy there, so their text comes from your own source. Only patches that start with
`uplink-patch 2` or 3 have such lines. Entries are the `+` and `=` lines of a hunk.

Some code moved to other files. `lists/moved.txt` names files with text from another original file.
Their patches can start with `uplink-patch 3` and have lines that name that file:

    =<first line> <count> <original file>

A new file in that list has a patch too, on top of an empty file. If you have the source,
`uv run python -I -m modtools diff FILE` shows the full change.

## Taking in a pull request

`./dev` and the tests run code of the branch that is checked out. Read a pull request before you
check it out and run it. Its patches can be read with

    ./dev update
    git -C game show

After the merge, `./dev update` brings the change into the source of the game. When a private history
is kept beside this repository, that also marks it as published there.

## Text of other people

`./dev save`, the hook before each commit and the maintainer's export compare every file with the
source of Uplink 1.55 and 1.31 and with one more mod, and refuse longer passages that are the same.
`leak-exceptions.txt` names the few places that were looked at and are fine. The exact hashes of
those sources are in `manifests/`.

## Versions for players

`port/` builds the game for macOS, Windows and Linux, with a launcher that finds Uplink. Such a build
refuses to run when no copy of Uplink is installed, because Uplink's licence demands it, and nothing
switches that off.

A build contains `reconnected.dat` with the files from `port/data/`. All other pictures, sounds and
music come out of the installed Uplink each time the game starts. A test shows that nothing in the
package is a file of Uplink.

A tag such as `v1.0` makes a draft of a release with the packages for all three systems.
