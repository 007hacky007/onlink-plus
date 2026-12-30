"""Command line for maintainers: python -m modtools <command>. Everybody else uses ./dev."""

import argparse
import sys
from pathlib import Path

from modtools import build, drive, export, inputs, leakcheck, port, run
from modtools.link import link_tree


def check_leaks(ws: Path, root: Path, scope: str) -> int:
    base = ws / inputs.BASE
    inputs.check_tree(base, inputs.read_manifest(root / inputs.BASE_MANIFEST))
    originals = leakcheck.Originals(base, root / "leak-exceptions.txt", inputs.other_texts(ws, root))
    match scope:
        case "history":
            files = [(f"{c}:{name}", name, data) for c, name, data in leakcheck.history_files(root)]
        case "staged":
            files = [(name, name, data) for name, data in leakcheck.staged_files(root)]
        case _:
            files = [(n, n, (root / n).read_bytes()) for n in leakcheck.public_files(root)]
    words, count = leakcheck.private_words(), 0
    if scope == "staged" and leakcheck.lines_with(leakcheck.next_identity(root), words):
        count += 1
        print("private word in the identity: set user.name and user.email for this repository")
    for shown, name, data in files:
        if leakcheck.lines_with(name.encode(), words):
            count += 1
            print(f"{shown}: private word in the path")
        for leak in originals.leaks(name, data):
            count += 1
            print(f"{shown}:{leak.line}: {leak.length} lines also in {leak.original_file}")
        for line in leakcheck.lines_with(data, words):
            count += 1
            print(f"{shown}:{line}: private word")
    print(f"{count} leaks")
    return 1 if count else 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="modtools")
    commands = parser.add_subparsers(dest="command", required=True)

    commands.add_parser("verify", help="check every input against its known hash")

    command = commands.add_parser("leakcheck", help="look for original text in public files")
    scope = command.add_mutually_exclusive_group()
    scope.add_argument("--staged", dest="scope", action="store_const", const="staged")
    scope.add_argument("--history", dest="scope", action="store_const", const="history")

    commands.add_parser("export", help="publish new private commits as public ones")
    command = commands.add_parser("apply", help="rebuild the full source tree")
    command.add_argument("out", type=Path)
    command = commands.add_parser("diff", help="show one file's full change")
    command.add_argument("path")

    command = commands.add_parser("link", help="compile the game for tests and link it")
    command.add_argument("--tree", type=Path, help="full source tree, such as apply's output")
    command.add_argument("--steps", type=Path, help="a test that clicks by itself, see drive.py")
    command.add_argument("out", type=Path)

    command = commands.add_parser("port", help="versions for players, see port/")
    actions = command.add_subparsers(dest="action", required=True)
    actions.add_parser("fetch", help="get the further libraries and check them")
    action = actions.add_parser("build", help="compile and link the game and the launcher")
    action.add_argument("system", choices=port.SYSTEMS)
    action.add_argument("out", type=Path, help="a new folder")
    action.add_argument("--tree", type=Path, help="full source tree, such as apply's output")
    action = actions.add_parser("pack", help="put a build into an archive")
    action.add_argument("system", choices=port.SYSTEMS)
    action.add_argument("folder", type=Path)
    action.add_argument("out", type=Path, help="a new file, .tar.gz for linux, .zip for the others")

    command = commands.add_parser("run", help="run a test build in a sealed container")
    command.add_argument("program", type=Path)
    command.add_argument("out", type=Path, help="empty directory for the log and the pictures")
    command.add_argument("--home", type=Path, required=True, help="empty, or of an earlier run")
    command.add_argument("--seconds", type=int, default=60)

    args = parser.parse_args(argv)
    ws, root = inputs.workspace(), inputs.public_root()
    tree = getattr(args, "tree", None) or ws / "private/uplink"
    try:
        match args.command:
            case "verify":
                inputs.verify_inputs(ws)
                print("all inputs match")
            case "leakcheck":
                return check_leaks(ws, root, args.scope or "files")
            case "export":
                others = inputs.other_texts(ws, root)
                ids = export.export_commits(ws / "private/uplink", root, ws / inputs.BASE, others)
                print(f"{len(ids)} commits exported")
            case "apply":
                export.apply_tree(ws / inputs.BASE, root, args.out)
            case "diff":
                print(export.show_diff(ws / inputs.BASE, root, args.path), end="")
            case "link":
                steps = drive.read(args.steps.read_text()) if args.steps else None
                link_tree(ws, tree, args.out, steps)
                print("linked a test that clicks by itself" if steps else "linked")
            case "port" if args.action == "fetch":
                port.fetch(ws / "inputs/port", port.read_libraries(port.LIBRARIES))
                print("all libraries match")
            case "port" if args.action == "build":
                print(port.build(ws, tree, args.system, args.out))
            case "port":
                port.pack(args.folder, args.system, args.out)
                print(args.out)
            case "run":
                result = run.run_program(ws, args.program, args.out, args.home, args.seconds)
                print(result.log)
                ended = "still ran at the end" if result.exit_code is None else "ended by itself"
                print(f"{ended}, exit code {result.exit_code}, {len(result.pictures)} pictures")
                return 1 if result.exit_code else 0
    except (inputs.InputError, export.ExportError, build.BuildError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
