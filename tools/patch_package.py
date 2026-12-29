#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Makes a signed patch (NBTDLT1, PROTOCOL.md "Patch updates") that turns an
installed version into a newer one: two packages (.nbt) of an application, or
two NBT Manager releases (.nbtr), signed with the key of the new one.

    python3 tools/patch_package.py --base OLD --new NEW --key KEY --output OUT.nbtd

Without --base, for an NBT Manager release only: the whole release,
compressed. tools/apply_patch.cpp checks a patch with the car's own code.
"""
import argparse
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import tarfile
import tempfile

SEGMENT = 4 << 20      # kPatchSegment (include/nbt/package/patch.hpp)
BASE_MAX = 8 << 20     # kPatchBaseMax
ZSTD = ("zstd", "-19", "--single-thread", "--no-progress", "-q", "-c")


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def run(command, data=None):
    done = subprocess.run([os.fspath(part) for part in command], input=data, capture_output=True, check=False)
    if done.returncode:
        raise ValueError(f"{command[0]} failed: {done.stderr.decode('utf-8', 'replace').strip()}")
    return done.stdout


def verify(public, signed, signature):
    with tempfile.NamedTemporaryFile() as file:
        file.write(signature)
        file.flush()
        run(("openssl", "dgst", "-sha256", "-verify", public, "-signature", file.name), signed)


class Package:
    """A signed file as the car sees it: `content` is what is installed (an
    application's executable, NBT Manager's whole release). With `public`, one
    not signed with that key is refused before anything else of it is read."""

    def __init__(self, path, public=None):
        data = Path(path).read_bytes()
        self.manager = data[:6] == b"NBTRLS"
        if not self.manager and data[:8] not in (b"NBTMGR1\n", b"NBTMGR2\n"):
            raise ValueError(f"{path}: neither a package nor an NBT Manager release")
        header = 16 if self.manager else 24
        manifest_size, signature_size = struct.unpack(">II", data[8:16])
        end = header + manifest_size
        if public:
            verify(public, data[:end], data[end:end + signature_size])
        fields = {}
        for line in data[header:end].decode("ascii").splitlines():
            name, _, value = line.partition("=")
            fields.setdefault(name, value)
        self.fields, self.signed, self.signature = fields, data[:end], data[end:end + signature_size]
        self.app = "manager" if self.manager else fields["app"]
        self.head, self.assets_frame, self.archive = b"", b"", b""
        if self.manager:
            self.content = data
            return
        self.head, payload = data[:end + signature_size], data[end + signature_size:]
        stored = int(fields.get("executable_stored", len(payload)))
        self.content = payload[:stored]
        if data[:8] == b"NBTMGR2\n":
            self.content = run(("zstd", "-d", "-q", "-c"), self.content)
        if sha256(self.content) != fields["sha256"]:
            raise ValueError(f"{path}: damaged")
        self.assets_frame = payload[stored:]
        if self.assets_frame:
            self.archive = run(("zstd", "-d", "-q", "-c"), self.assets_frame)


def assets_tree(archive, folder):
    """The digest of the archive's files as the car has them (assetTreeDigest)."""
    path = Path(folder) / "assets.tar"
    path.write_bytes(archive)
    files = []
    with tarfile.open(path) as tar:
        for entry in tar:
            if entry.isfile():
                kind = b"x" if entry.mode & 0o100 else b"f"
                files.append(hashlib.sha256(kind + entry.name.encode() + b"\0" +
                                            tar.extractfile(entry).read()).digest())
    path.unlink()
    return sha256(b"".join(sorted(files)))


def ranges(at, size, base_size):
    """Where in the installed file a segment's bytes may be: around the same
    place counted from the start, and from the end."""
    if base_size <= BASE_MAX:
        return {(0, base_size)}
    middle = (BASE_MAX - SEGMENT) // 2
    return {(min(max(place - middle, 0), base_size - BASE_MAX), BASE_MAX)
            for place in (at, at + base_size - size)}


def segments(base, new, folder):
    source, against = Path(folder) / "segment", Path(folder) / "base"
    out = []
    for at in range(0, len(new), SEGMENT):
        source.write_bytes(new[at:at + SEGMENT])
        best = None
        for offset, length in sorted(ranges(at, len(new), len(base))):
            against.write_bytes(base[offset:offset + length])
            prefix = (f"--patch-from={against}",) if length else ()
            frame = run((*ZSTD, *prefix, source))
            if best is None or len(frame) < len(best[2]):
                best = offset, length, frame
        out.append(struct.pack(">III", best[0], best[1], len(best[2])) + best[2])
    return b"".join(out)


def same_target(base, new):
    if base is not None and (base.app != new.app or base.fields["platform"] != new.fields["platform"]):
        raise ValueError("the two files are not of one application and head unit")


def make(base, new, key, bundled=False):
    """The patch's bytes; `base` None: a whole NBT Manager release, compressed.
    `bundled`: `base` is another application, installed just before `new`
    (tools/bundled_apps.py)."""
    if base is None and not new.manager:
        raise ValueError("an application's patch needs --base")
    if not bundled:
        same_target(base, new)
    content = base.content if base else b""
    with tempfile.TemporaryDirectory() as folder:
        public = Path(folder) / "public.pem"
        public.write_bytes(run(("openssl", "pkey", "-in", key, "-pubout")))
        verify(public, new.signed, new.signature)
        body = segments(content, new.content, folder)
        kept = bool(new.archive) and base.archive == new.archive
        assets = "kept" if kept else "full" if new.archive else "none"
        tree = f"assets_tree={assets_tree(new.archive, folder)}\n" if kept else ""
    payload = new.head + body + (b"" if kept else new.assets_frame)
    manifest = (f"app={new.app}\nversion={new.fields['version']}\n"
                f"base_size={len(content)}\nbase_sha256={sha256(content)}\n"
                f"size={len(new.content)}\nsha256={sha256(new.content)}\n"
                f"head_size={len(new.head)}\nsegments_size={len(body)}\nassets={assets}\n{tree}"
                f"stored_size={len(payload)}\nstored_sha256={sha256(payload)}\n").encode("ascii")
    signed = struct.pack(">8sII", b"NBTDLT1\n", len(manifest), 384) + manifest
    signature = run(("openssl", "dgst", "-sha256", "-sign", key), signed)
    if len(signature) != 384:
        raise ValueError("signing failed; provide an RSA-3072 private key")
    return signed + signature + payload


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--base", type=Path, help="the installed version's package or release")
    parser.add_argument("--new", type=Path, required=True)
    parser.add_argument("--key", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        patch = make(Package(args.base) if args.base else None, Package(args.new), args.key)
        with args.output.open("xb") as output:
            output.write(patch)
    except (OSError, KeyError, ValueError) as error:
        sys.exit(f"patch_package: {error}")
    print(f"{args.output}: {len(patch)} bytes, {100 * len(patch) // args.new.stat().st_size}% of the full file")


if __name__ == "__main__":
    main()
