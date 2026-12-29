#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The record of the simulator's check, without which nothing is released.

    python3 tools/simulator_check.py digest               # what this commit ships
    python3 tools/simulator_check.py record <report.md>   # `nbt-sim release-check --record` does it
    python3 tools/simulator_check.py verify [--simulator DIR]   # release.yml, before signing

The simulator needs BMW's files, so it runs on a maintainer's machine, never in CI. It writes
release/simulator-check.txt: a digest of everything a release is built from, the simulator's own
commit with the digest of its known problems, and every step's result. release.yml computes the
digest of the tagged commit; one changed source line after the check, and it does not sign.

verify refuses a record that lacks a step of STEPS, that an older simulator wrote (no commit), or
in which a step of NBT EVO passed only when it was done again (`again=`), unless
release/simulator-retries.txt names that step for these sources with the reason. --simulator, a
clone of the simulator's main branch: the commit must be on it, with those known problems.
"""
import hashlib
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
RECORD = ROOT / "release" / "simulator-check.txt"
RETRIES = ROOT / "release" / "simulator-retries.txt"
# Every step of `nbt-sim release-check`, per unit: the one list `record` and `verify` both read. A
# step the simulator gains is added here first.
STEPS = {"NBT EVO": ("evo-gate", "evo-sweep", "evo-apps", "evo-update", "evo-guard"),
         "NBT": ("nbt-gate", "nbt-idrive", "nbt-sweep", "nbt-update"),
         "EntryNav2": ("entrynav2-gate", "entrynav2-sweep", "entrynav2-apps", "entrynav2-update")}
UNITS = tuple(STEPS)
EXPECTED = [step for unit in UNITS for step in STEPS[unit]]
KNOWN = "host/nbtsim/known-problems.json"  # in the simulator: what a sweep lets through
AGAIN = r"([a-z][a-z0-9-]*): ([1-9]\d*) runs, at first: (\S.*)"  # a step that failed, then passed
RETRY = re.compile(r"([0-9a-f]{12,64})\s+([a-z][a-z0-9-]*):\s+(\S.*)")  # release/simulator-retries.txt
# Not in any release: documents, tests, the workflows (they are checked by running).
APART = re.compile(r"(docs|tests|\.github|\.claude|ci|LICENSES|legal)/|release/(notes/|[a-z-]+\.txt$)|"
                   r"tools/(simulator_check|run_tests|pre_commit|check_[a-z_]+|stack_report)\.py|"
                   r"[^/]*\.md$|\.(git|clang|pre-commit)[^/]*$")


def git(*args):
    return subprocess.run(["git", "-C", ROOT, *args], check=True, capture_output=True).stdout


def digest():
    """Every tracked file a release is built from, at HEAD: mode, content, path (sdk.ref names the SDK)."""
    found = hashlib.sha256()
    for entry in git("ls-tree", "-r", "-z", "HEAD").split(b"\0"):
        if entry and not APART.match(entry.split(b"\t", 1)[1].decode()):
            found.update(entry + b"\0")
    return found.hexdigest()


def results(report):
    """What a release-check report says: units, steps, the simulator, the steps done again; exits on one
    that is not a full pass of every step, or that an older simulator wrote."""
    text = Path(report).read_text(encoding="utf-8")
    units = re.findall(r"^- (NBT EVO|NBT|EntryNav2): (NBT Manager \S+)", text, re.M)
    steps = re.findall(r"^\| ([a-z][a-z0-9-]*) \| (\S+) \| [^|]* \| (.*) \|$", text, re.M)
    names = [name for name, _, _ in steps]
    missing = [unit for unit in UNITS if unit not in dict(units)]
    absent = [name for name in EXPECTED if name not in names]
    unknown = [name for name in names if name not in EXPECTED or names.count(name) > 1]
    bad = [name for name, result, _ in steps if result != "pass"]
    if missing or absent or unknown or bad or not re.search(r"^PASSED$", text, re.M):
        sys.exit(f"simulator_check: not a full pass: units missing {missing}, steps missing {absent}, "
                 f"not steps of STEPS {unknown}, failed {bad}")
    simulator = re.search(r"^- Simulator: ([0-9a-f]{40}), known problems ([0-9a-f]{64})$", text, re.M)
    if not simulator:
        sys.exit("simulator_check: the report does not name the simulator's commit and its known problems: "
                 "update the simulator and run the check again")
    again = re.findall(rf"^- Again: {AGAIN}$", text, re.M)
    untold = [name for name, _, summary in steps if summary.startswith("failed at first") and name not in dict(
        (name, runs) for name, runs, _ in again)]
    stray = [name for name, _, _ in again if name not in names]
    if untold or stray:
        sys.exit(f"simulator_check: done again without its first failure {untold}, or not a step {stray}")
    return units, names, simulator.groups(), again


def record(report, sources):
    units, names, (commit, known), again = results(report)
    if sources != digest():
        sys.exit("simulator_check: HEAD's sources are not the ones that were checked: run the check again")
    lines = ["# Written by `nbt-sim release-check --record` (simulator), checked by release.yml",
             "# (tools/simulator_check.py). Never by hand: a change of the sources needs a new check.",
             f"sources={sources}", f"simulator={commit}", f"known-problems={known}"]
    lines += [f"unit={unit}: {version}" for unit, version in units]
    lines += [f"pass={name}" for name in names]
    lines += [f"again={name}: {runs} runs, at first: {first}" for name, runs, first in again]
    RECORD.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"simulator_check: {RECORD} written: commit it before the tag")
    for name in refused(sources, again):
        print(f"simulator_check: {name} failed at first: no release with this record, unless {RETRIES.name} "
              f"names it for these sources with the reason ({sources[:12]} {name}: ...)")


def refused(sources, again):
    """The steps of NBT EVO done again that release/simulator-retries.txt does not name for these sources."""
    allowed = set()
    for number, line in enumerate(RETRIES.read_text(encoding="utf-8").splitlines() if RETRIES.exists() else [], 1):
        if line.strip() and not line.startswith("#"):
            match = RETRY.fullmatch(line.strip())
            if not match:
                sys.exit(f"{RETRIES}:{number}: not '<sources, 12 characters or more> <step>: <reason>'")
            if sources.startswith(match[1]):
                allowed.add(match[2])
    return [name for name, _, _ in again if name in STEPS["NBT EVO"] and name not in allowed]


def published(folder, commit, known):
    """An exit unless `commit` is on the branch checked out in `folder`, the simulator, with those known problems."""
    def simulator(*args):
        return subprocess.run(["git", "-C", folder, *args], capture_output=True, check=False)
    if simulator("merge-base", "--is-ancestor", commit, "HEAD").returncode:
        sys.exit(f"simulator_check: the simulator's commit {commit[:12]} is not on its main branch: push the "
                 "simulator, then run the check again")
    shown = simulator("show", f"{commit}:{KNOWN}")
    if shown.returncode or hashlib.sha256(shown.stdout).hexdigest() != known:
        sys.exit(f"simulator_check: the check ran with other known problems than the simulator's commit "
                 f"{commit[:12]} holds ({KNOWN})")


def verify(simulator=None):
    text = RECORD.read_text(encoding="utf-8") if RECORD.exists() else ""
    lines = [line for line in text.splitlines() if line and not line.startswith("#")]
    found = {}
    for line in lines:
        key, _, value = line.partition("=")
        found.setdefault(key, []).append(value)
    sources, commit, known = (found.get(key, [""]) for key in ("sources", "simulator", "known-problems"))
    units = [value.split(": ")[0] for value in found.get("unit", [])]
    if len(sources) != 1 or not re.fullmatch(r"[0-9a-f]{64}", sources[0]) or sorted(units) != sorted(UNITS):
        sys.exit("simulator_check: no record of a full simulator check (nbt-sim release-check --record)")
    if len(commit) != 1 or not re.fullmatch(r"[0-9a-f]{40}", commit[0]) or len(known) != 1 or not re.fullmatch(
            r"[0-9a-f]{64}", known[0]):
        sys.exit("simulator_check: the record does not name the simulator's commit and its known problems (an "
                 "older simulator wrote it): update the simulator, run nbt-sim release-check --record again")
    passed = found.get("pass", [])
    again = [re.fullmatch(AGAIN, value) for value in found.get("again", [])]
    other = sorted(set(found) - {"sources", "simulator", "known-problems", "unit", "pass", "again"})
    if sorted(passed) != sorted(EXPECTED) or None in again or other or any(
            match[1] not in passed for match in again if match):
        sys.exit(f"simulator_check: not a record of every step: missing {[n for n in EXPECTED if n not in passed]}, "
                 f"not steps of STEPS or twice {[n for n in passed if n not in EXPECTED or passed.count(n) > 1]}, "
                 f"lines not understood {other + [v for v, m in zip(found.get('again', []), again) if not m]}")
    if sources[0] != digest():
        sys.exit("simulator_check: the sources changed since the simulator's check: "
                 "run nbt-sim release-check --record again and commit the record")
    again = [match.groups() for match in again]
    failed = refused(sources[0], again)
    if failed:
        sys.exit(f"simulator_check: on NBT EVO {failed} failed, then passed when done again. A failure is the "
                 f"manager's until shown otherwise: fix it and run a new check, or name each in {RETRIES.name} "
                 f"('{sources[0][:12]} <step>: <why it is not the manager's>')")
    if simulator:
        published(simulator, commit[0], known[0])
    for name, runs, first in again:
        print(f"simulator_check: {name} passed after {runs} runs, at first: {first}")
    print("simulator_check: OK, these sources passed on " + ", ".join(UNITS)
          + ("" if simulator else " (the simulator's commit was not looked up: --simulator)"))


def main():
    command, *rest = sys.argv[1:] or [""]
    if command == "digest" and not rest:
        print(digest())
    elif command == "record" and len(rest) in (1, 2):
        record(rest[0], rest[1] if len(rest) == 2 else digest())
    elif command == "verify" and (not rest or (len(rest) == 2 and rest[0] == "--simulator")):
        verify(*rest[1:])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
