#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""No test of the last release goes away unsaid: ci.yml, on every push and before every release.

    python3 tools/check_tests_kept.py [--tag vX.Y.Z] [--fetch]

The tests of tests/test_*.py (<Class>.<test>) and tests/test_*.c, .cpp (main, and each function
`void name()`) at the last release (the highest v* tag that is not this commit's own; --fetch asks
origin, in a shallow clone) are compared with the ones here. One that is gone or renamed, its file
too, is named in release/changed-tests.txt with the reason, and so is one that the last release's
copy may no longer pass (tools/run_tests.py leaves it out of the previous release's tests):

    v0.57.1 tests/test_qr.py::QrTests.test_rounds_corners: the QR code has square corners again

One test a line. A whole file (no ::) was allowed until v0.56.1: only those six lines remain. In a
C or C++ file a line names, every other test is as the last release had it.
"""
import argparse
import ast
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
LINE = re.compile(r"(v\d+\.\d+\.\d+)\s+(tests/[\w./-]+?)(?:::([\w.]+))?:\s+(\S.*)")
# Whole files, from before a line named one test. Never a new one.
WHOLE = {("v0.56.0", "tests/test_display_probe.py"), ("v0.56.0", "tests/test_car_screen.py"),
         ("v0.56.1", "tests/test_controller_feed.cpp"), ("v0.56.1", "tests/test_app_host.py"),
         ("v0.56.1", "tests/test_bridge.cpp"), ("v0.56.1", "tests/test_release.py")}
TEST_FILE = re.compile(r"tests/test_\w+\.(py|c|cpp)")
C_TEST = re.compile(r"^(?:static )?(?:void (\w+)\((?:void)?\)|int (main)\(.*\)) \{\n(.*?)^\}$", re.M | re.S)
VERSION = re.compile(r"v(\d+)\.(\d+)\.(\d+)")


def git(*args, root=ROOT):
    done = subprocess.run(["git", "-C", str(root), *args], capture_output=True, text=True, check=False)
    if done.returncode:
        sys.exit(f"check_tests_kept: git {' '.join(args)}: {done.stderr.strip()}")
    return done.stdout


def tests(name, text):
    """{test: its text} of one test file (a Python test's text is not compared: empty)."""
    if name.endswith(".py"):
        return {f"{cls.name}.{item.name}": "" for cls in ast.parse(text).body if isinstance(cls, ast.ClassDef)
                for item in cls.body if isinstance(item, (ast.FunctionDef, ast.AsyncFunctionDef))
                and item.name.startswith("test")}
    return {void or main: body for void, main, body in C_TEST.findall(text)}


def last_release(root, fetch):
    """As the SDK's tools/previous_tests.py: the highest vX.Y.Z tag that is not this commit's own."""
    head = "" if git("status", "--porcelain", "--untracked-files=no", root=root) else git("rev-parse", "HEAD", root=root).strip()
    if fetch:
        lines = [line.split() for line in git("ls-remote", "--tags", "origin", root=root).splitlines()]
        at = {ref.removeprefix("refs/tags/"): commit for commit, ref in lines}
        found = {name: at.get(name + "^{}", commit) for name, commit in at.items()}
    else:
        found = {name: git("rev-parse", name + "^{commit}", root=root).strip()
                 for name in git("tag", "-l", "v*", root=root).split()}
    found = [name for name, commit in found.items() if VERSION.fullmatch(name) and commit != head]
    if not found:
        sys.exit("check_tests_kept: no release tag to compare with (--fetch asks origin)")
    tag = max(found, key=lambda name: [int(part) for part in VERSION.fullmatch(name).groups()])
    if fetch:
        depth = ["--depth", "1"] if git("rev-parse", "--is-shallow-repository", root=root).strip() == "true" else []
        git("fetch", "--quiet", *depth, "origin", f"+refs/tags/{tag}:refs/tags/{tag}", root=root)
    return tag


def meant(root, tag):
    """{(file, test)} of release/changed-tests.txt for `tag`, and what is wrong with the file's lines."""
    path, found, wrong = root / "release" / "changed-tests.txt", set(), []
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines() if path.exists() else [], 1):
        if not line.strip() or line.startswith("#"):
            continue
        match = LINE.fullmatch(line.strip())
        if not match:
            wrong.append(f"{path.name}:{number}: not '<tag> tests/<file>::<test>: <reason>'")
        elif not match[3] and (match[1], match[2]) not in WHOLE:
            wrong.append(f"{path.name}:{number}: {match[2]} is a whole file: name each test, {match[2]}::<test>")
        elif match[3] and match[1] == tag:
            found.add((match[2], match[3]))
    return found, wrong


def check(root, tag):
    """What is wrong: lines of release/changed-tests.txt, and tests of `tag` that went away unsaid."""
    allowed, wrong = meant(root, tag)
    then = {}
    for name in git("ls-tree", "-r", "--name-only", tag, "--", "tests", root=root).splitlines():
        if TEST_FILE.fullmatch(name):
            then[name] = tests(name, git("show", f"{tag}:{name}", root=root))
    for name, test in sorted(allowed):
        if test not in then.get(name, {}):
            wrong.append(f"changed-tests.txt: {name}::{test} is no test of {tag}")
    for name, old in sorted(then.items()):
        path = root / name
        new = tests(name, path.read_text(encoding="utf-8")) if path.is_file() else {}
        named = {test for file, test in allowed if file == name}
        for test in old:
            if test in named:
                continue
            if test not in new:
                wrong.append(f"{name}::{test} of {tag} is gone" + ("" if path.is_file() else " (the file is)"))
            elif named and old[test] != new[test] and not (
                    test == "main" and set(old[test].splitlines()) <= set(new[test].splitlines())):
                # main only gained calls of new tests: nothing v<tag> ran is lost
                wrong.append(f"{name}::{test} changed too: changed-tests.txt names only {sorted(named)} in this file")
    return wrong, sum(len(found) for found in then.values())


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--tag", help="the release to compare with (default: the last release)")
    parser.add_argument("--fetch", action="store_true", help="ask origin for the last release's tag")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    tag = args.tag or last_release(args.root, args.fetch)
    wrong, count = check(args.root, tag)
    for line in wrong:
        print(f"check_tests_kept: {line}")
    if wrong:
        print(f"check_tests_kept: FAILED: put the test back, or name it in release/changed-tests.txt "
              f"('{tag} tests/<file>::<test>: <reason>'): each line is something {tag} checked and this does not")
        return 1
    print(f"check_tests_kept: OK, the {count} tests of {tag} are all here or named")
    return 0


if __name__ == "__main__":
    sys.exit(main())
