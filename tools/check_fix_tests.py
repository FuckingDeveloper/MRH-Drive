#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""A test with every fix: ci.yml, on each push to main; before pushing: `... origin/main HEAD`.

    python3 tools/check_fix_tests.py <before> <after>

Each commit of <before>..<after> that changes a file of src/ or plugin/ changes one of tests/ too
(AGENTS.md: a fix's test fails on the old code), or says in its message why none can:

    No-test: only a comment moved
"""
import re
import subprocess
import sys


def git(*args):
    done = subprocess.run(["git", *args], capture_output=True, text=True, check=False)
    if done.returncode:
        sys.exit(f"check_fix_tests: git {' '.join(args)}: {done.stderr.strip()}")
    return done.stdout


def untested(commit):
    """True when `commit` changes the manager's code and no test, with no reason given."""
    files = git("diff-tree", "--root", "--no-commit-id", "--name-only", "-r", commit).split("\n")
    code = [name for name in files if name.startswith(("src/", "plugin/")) and not name.endswith(".md")]
    if not code or any(name.startswith("tests/") for name in files):
        return False
    return not re.search(r"^No-test: \S", git("log", "-1", "--format=%(trailers:key=No-test)", commit), re.M)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    before, after = sys.argv[1:]
    if not before.strip("0"):
        print("check_fix_tests: a new branch, nothing to compare with")
        return 0
    commits = git("rev-list", "--no-merges", "--reverse", f"{before}..{after}").split()
    bad = [commit for commit in commits if untested(commit)]
    for commit in bad:
        print(f"check_fix_tests: {git('log', '-1', '--format=%h %s', commit).strip()}: changes src/ or plugin/ "
              "and no file of tests/")
    if bad:
        print("check_fix_tests: FAILED: add the test that fails without the change, or a 'No-test: <reason>' "
              "line at the end of the commit's message")
        return 1
    print(f"check_fix_tests: OK, {len(commits)} commits")
    return 0


if __name__ == "__main__":
    sys.exit(main())
