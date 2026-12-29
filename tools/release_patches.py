#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""A release's patches (.nbtd, PROTOCOL.md "Patch updates"), for the release workflows.

    release_patches.py fetch --repository OWNER/NAME --name NAME --version X.Y.Z --output BASES
    release_patches.py make --bases BASES --key KEY --public PUBLIC FILE...
    release_patches.py check --tool nbt-apply-patch --public PUBLIC --repository OWNER/NAME FOLDER

fetch: the versions to patch from, the STABLE newest stable releases before X.Y.Z and the BETAS newest
pre-releases, into BASES/<version>/: a car goes from any of them to X.Y.Z in one step. make, in the signing job: beside each FILE (NAME-X.Y.Z[-x86|
-entrynav2].nbt or .nbtr) its patches, NAME-X.Y.Z[mark]-from-<version>.nbtd, and for NBT Manager
-whole.nbtd, the whole release compressed, for a car with another version. One above LIMIT percent of
the full file, or no smaller than -whole, is left out. A base not signed with PUBLIC is refused before
anything of it is decoded. check, in the verifying job: every patch in FOLDER, applied with the car's
own code to the published file it names, gives the full file beside it.

fetch and check read releases with the GitHub CLI (GH_TOKEN).
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import patch_package  # noqa: E402

STABLE, BETAS = 10, 20
LIMIT = 60
VERSION = r"(?:0|[1-9]\d{0,2})(?:\.(?:0|[1-9]\d{0,2})){2}"
PLATFORMS = {"": "", "-x86": "qnx6.5-x86", "-entrynav2": "linux3.12-armv7hf"}  # "": each file's default
FULL = re.compile(rf"([a-z0-9_-]+?)-({VERSION})((?:-x86|-entrynav2)?)(\.nbtr?)")
PATCH = re.compile(rf"(([a-z0-9_-]+?)-{VERSION}((?:-x86|-entrynav2)?))-(?:whole|from-({VERSION}))\.nbtd")


def number(version):
    return tuple(map(int, version.split(".")))


def kind(name):
    return ".nbtr" if name == "nbt-manager" else ".nbt"


def gh(*args):
    done = subprocess.run(("gh", *args), capture_output=True, text=True, check=False)
    if done.returncode:
        raise ValueError(f"gh {args[0]} {args[1]}: {done.stderr.strip()}")
    return done.stdout


def pick(releases, name, version, after="0.0.0", prefix=""):
    """[(version, tag, files)] to patch from, of releases [(tag, is pre-release, asset names)]."""
    found = {False: [], True: []}
    for tag, beta, assets in releases:
        match = re.fullmatch(re.escape(prefix) + rf"v({VERSION})", tag)
        if not match or not number(after) < number(match[1]) < number(version):
            continue
        files = [f"{name}-{match[1]}{mark}{kind(name)}" for mark in PLATFORMS]
        files = [file for file in files if file in assets]
        if files:
            found[beta].append((match[1], tag, files))
    newest = {beta: sorted(some, key=lambda r: number(r[0]), reverse=True) for beta, some in found.items()}
    return newest[False][:STABLE] + newest[True][:BETAS]


def each(work, items, at_once=8):
    """work(item) for every item, some at a time; its results in the items' order."""
    with ThreadPoolExecutor(at_once) as pool:
        return list(pool.map(work, items))


def download(repository, tag, files, folder):
    patterns = [part for file in files for part in ("--pattern", file)]
    gh("release", "download", tag, "--repo", repository, "--dir", str(folder), *patterns)


def fetch(args):
    listed = gh("api", "--paginate", f"repos/{args.repository}/releases?per_page=100", "--jq",
                '.[] | select(.draft | not) | [.tag_name, (.prerelease | tostring), ([.assets[].name] | join(" "))] | @tsv')
    releases = [(tag, beta == "true", assets.split()) for tag, beta, assets in
                (line.split("\t") for line in listed.splitlines())]
    args.output.mkdir(parents=True)
    picked = pick(releases, args.name, args.version, args.after, args.tag_prefix)
    each(lambda one: download(args.repository, one[1], one[2], args.output / one[0]), picked)
    print("\n".join(f"{version}: {' '.join(files)}" for version, _, files in picked) or "no earlier version")


def bases(name, folder):
    """(what the patch is called, the file it is from) for a release's file, the whole one first."""
    whole = [("whole", None)] if name[4] == ".nbtr" else []
    return whole + [(f"from-{version.name}", old) for version in sorted(folder.iterdir(), key=lambda f: number(f.name))
                    for old in [version / f"{name[1]}-{version.name}{name[3]}{name[4]}"] if old.exists()]


def make(args):
    for path in args.files:
        name = FULL.fullmatch(path.name)
        if not name:
            raise ValueError(f"{path.name}: not a release's file")
        new, size = patch_package.Package(path), path.stat().st_size

        def one(item, new=new):
            old = item[1]
            try:  # one that cannot be used costs its patch, not the release
                base = patch_package.Package(old, args.public) if old else None
                patch_package.same_target(base, new)
            except (KeyError, ValueError) as error:
                return error
            return patch_package.make(base, new, args.key)

        whole = size
        found = bases(name, args.bases)
        for (what, old), patch in zip(found, each(one, found, os.cpu_count() or 1)):
            output = path.with_name(f"{path.name.removesuffix(name[4])}-{what}.nbtd")
            if isinstance(patch, Exception):
                print(f"::warning::no {output.name}: {patch}")
                continue
            kept = 100 * len(patch) <= LIMIT * size and (not old or len(patch) < whole)
            whole = whole if old else len(patch)
            if kept:
                with output.open("xb") as file:
                    file.write(patch)
            print(f"{output.name}: {len(patch)} bytes, {100 * len(patch) // size}% of the full file"
                  f"{'' if kept else ', left out'}")


def check(args):
    with tempfile.TemporaryDirectory() as folder:
        def one(path):
            name = PATCH.fullmatch(path.name)
            if not name:
                raise ValueError(f"{path.name}: not a patch's name")
            platform = ["--platform", PLATFORMS[name[3]]] if PLATFORMS[name[3]] else []
            full, old = args.folder / (name[1] + kind(name[2])), []
            if name[4]:
                old = [Path(folder, f"{name[2]}-{name[4]}{name[3]}{kind(name[2])}")]
                download(args.repository, f"{args.tag_prefix}v{name[4]}", [old[0].name], folder)
            command = [args.tool.resolve(), *platform, path, args.public, full, *old]
            done = subprocess.run(list(map(str, command)), capture_output=True, text=True, check=False)
            for file in old:
                file.unlink()
            if done.returncode:
                raise ValueError(f"{path.name}: {done.stderr.strip()}")
            return f"{path.name}: gives {full.name}"

        print("\n".join(each(one, sorted(args.folder.glob("*.nbtd")))) or "no patches")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(required=True)

    def command(run):
        added = commands.add_parser(run.__name__)
        added.set_defaults(run=run)
        return added

    def releases(added):
        added.add_argument("--repository", required=True)
        added.add_argument("--tag-prefix", default="", help="before the v of the repository's tags")

    one = command(fetch)
    releases(one)
    one.add_argument("--name", required=True, help="nbt-manager, or the application's id")
    one.add_argument("--version", required=True, help="the release being made")
    one.add_argument("--after", default="0.0.0", help="only versions newer than this")
    one.add_argument("--output", type=Path, required=True)
    one = command(make)
    one.add_argument("--bases", type=Path, required=True)
    one.add_argument("--key", type=Path, required=True)
    one.add_argument("--public", type=Path, required=True, help="the key the earlier versions are signed with")
    one.add_argument("files", type=Path, nargs="+")
    one = command(check)
    releases(one)
    one.add_argument("--tool", type=Path, required=True)
    one.add_argument("--public", type=Path, required=True)
    one.add_argument("folder", type=Path)
    args = parser.parse_args()
    try:
        args.run(args)
    except (OSError, KeyError, ValueError) as error:
        sys.exit(f"::error::release_patches: {error}")


if __name__ == "__main__":
    main()
