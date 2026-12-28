#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""One release a day: release.yml's first job, before anything is built.

    python3 tools/check_release_pace.py --version X.Y.Z --releases releases.json [--now TIME]

releases.json is GitHub's list (`gh api repos/<owner>/<repo>/releases`), betas included. A release
less than HOURS after the one before it is refused, unless both hold:

  - its notes, release/notes/X.Y.Z.md, have a "### Fixed" section and no other;
  - release/early-releases.txt names this very version with the reason:

        v0.58.1: the menu stayed black on an NBT after 0.58.0 (#63)
"""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent
HOURS = 20
LINE = re.compile(r"v(\d+\.\d+\.\d+):\s+(\S.*)")


def last(releases, version):
    """(tag, when) of the newest published release that is not `version`'s own, or None."""
    found = [(datetime.fromisoformat(entry["published_at"].replace("Z", "+00:00")), entry["tag_name"])
             for entry in releases if entry.get("published_at") and entry["tag_name"] != f"v{version}"]
    return max(found)[::-1] if found else None


def early(root, version):
    """Why this version may come early, or an exit saying what is missing."""
    notes = root / "release" / "notes" / f"{version}.md"
    headings = re.findall(r"^#+ .*$", notes.read_text(encoding="utf-8") if notes.exists() else "", re.M)
    if not headings or set(headings) != {"### Fixed"}:
        sys.exit(f"its notes ({notes.name}) hold more than fixes: {headings or 'no section'}")
    path = root / "release" / "early-releases.txt"
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines() if path.exists() else [], 1):
        if line.strip() and not line.startswith("#"):
            match = LINE.fullmatch(line.strip())
            if not match:
                sys.exit(f"{path}:{number}: not 'vX.Y.Z: <reason>'")
            if match[1] == version:
                return match[2]
    sys.exit(f"release/early-releases.txt does not name v{version} with the reason")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--version", required=True)
    parser.add_argument("--releases", required=True, type=Path)
    parser.add_argument("--now", help="the time it is (default: now)")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    releases = json.loads(args.releases.read_text(encoding="utf-8"))
    if not isinstance(releases, list):
        sys.exit("check_release_pace: not GitHub's list of releases")
    now = datetime.fromisoformat(args.now.replace("Z", "+00:00")) if args.now else datetime.now(timezone.utc)
    before = last(releases, args.version)
    if not before:
        print("check_release_pace: OK, the first release")
        return 0
    hours = (now - before[1]).total_seconds() / 3600
    if hours >= HOURS:
        print(f"check_release_pace: OK, {before[0]} was published {hours:.0f} h ago")
        return 0
    try:
        reason = early(args.root, args.version)
    except SystemExit as missing:
        sys.exit(f"check_release_pace: {before[0]} was published {hours:.1f} h ago, a release needs {HOURS} h: "
                 f"wait, or (a fix that cannot wait) {missing}")
    print(f"check_release_pace: OK, {hours:.1f} h after {before[0]}, fixes only: {reason}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
