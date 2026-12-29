# SPDX-License-Identifier: MPL-2.0
"""Patch updates (PROTOCOL.md "Patch updates"): made by tools/patch_package.py,
applied by the car to the version installed there."""
import hashlib
import os
from pathlib import Path
import random
import socket
import struct
import subprocess
import sys
import time

import test_assets as fixture
from phone_client import SoftwarePhone

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import patch_package  # noqa: E402

BUILD = fixture.BUILD
PROBE = BUILD / "transaction-probe"
APPLY = BUILD / "nbt-apply-patch"
DAEMON = BUILD / "managerd-test"
ASSETS = {"readme.txt": b"assets\n" * 50, "levels/one/map.bin": bytes(range(256)) * 40, "levels/empty": b"",
          "bin/run.sh": b"#!/bin/sh\n", "nbt/name.txt": b"Named by its files\n"}
OTHER = dict(ASSETS, **{"readme.txt": b"changed\n"})
run, sha, elf = fixture.run, fixture.sha, fixture.elf


def program(seed, size, version):
    """A program of `size` bytes, most of them the same in every version."""
    data = bytearray(elf(version) + random.Random(seed).randbytes(size))
    for at in range(500, len(data), 200000):
        data[at:at + len(version)] = version
    return bytes(data) + version * 100


def parts(patch):
    size = struct.unpack(">I", patch[8:12])[0]
    lines = [line.split("=", 1) for line in patch[16:16 + size].decode().splitlines()]
    return dict(lines), patch[16 + size + 384:]


def sign(key, fields, payload):
    """`payload` described and signed again: a patch only a broken tool would make."""
    fields = dict(fields, stored_size=len(payload), stored_sha256=sha(payload))
    manifest = "".join(f"{name}={value}\n" for name, value in fields.items()).encode()
    signed = struct.pack(">8sII", b"NBTDLT1\n", len(manifest), 384) + manifest
    return signed + run("openssl", "dgst", "-sha256", "-sign", key, input=signed).stdout + payload


class PatchFixture(fixture.KeyFixture):
    """v1 installed, with ASSETS; packages of it and of other versions."""

    def setUp(self):
        super().setUp()
        self.root = self.dir / "managed"
        for part in ("data/test", "apps/test/bin", "state/test", "state/manager", "trust/apps", "trust/keys"):
            (self.root / part).mkdir(parents=True, exist_ok=True)
        for path in [self.root, *self.root.rglob("*")]:
            path.chmod(0o700)
        self.active = self.root / "apps/test/bin/app"
        self.assets = self.root / "apps/test/assets"
        self.state = self.root / "state/test"
        self.v1, self.v2 = program(1, 60000, b"one"), program(1, 60000, b"two")
        self.private(self.root / "trust/apps/test.conf", b"NBTAPP1\ncompat=demo-1\n")
        self.install(self.v1, 1, ASSETS)

    @staticmethod
    def private(path, data):
        path.write_bytes(data)
        path.chmod(0o600)

    def package(self, payload, sequence, files=None):
        output = self.dir / f"{sequence}-{len(list(self.dir.iterdir()))}.nbt"
        args = ["--assets", self.folder(f"folder-{len(list(self.dir.iterdir()))}", files)] if files else []
        result = self.pack(output, payload, sequence, *args)
        self.assertEqual(result.returncode, 0, result.stderr)
        return output

    def install(self, payload, sequence, files=None):
        """`payload` as the installed version, through a full package's update."""
        first = elf(b"first")
        self.active.write_bytes(first)
        self.active.chmod(0o700)
        self.private(self.state / "installed",
                     ("NBTSTATE1\nsequence=00000000000000000001\nhighwater=00000000000000000001\n"
                      f"version=v0\nsha256={sha(first)}\n").encode())
        self.base = self.package(payload, sequence, files)
        self.private(self.state / "upload", self.base.read_bytes())
        for step in ("begin", "confirm"):
            result = self.command(step)
            self.assertEqual(result.returncode, 0, result.stderr)
        (self.state / "upload").unlink(missing_ok=True)

    def command(self, command, fault=None):
        env = dict(os.environ, NBT_TEST_FAULT=fault) if fault else None
        return run(PROBE, self.root, "test", command, env=env)

    def patch(self, new, base=None, key=None):
        return patch_package.make(patch_package.Package(base or self.base), patch_package.Package(new),
                                  key or self.key)

    def installed(self):
        files = {p.relative_to(self.assets).as_posix(): (p.read_bytes(), p.stat().st_mode & 0o777)
                 for p in self.assets.rglob("*") if p.is_file()} if self.assets.exists() else None
        return self.active.read_bytes(), files, (self.state / "installed").read_bytes()

    def leftovers(self):
        return list(self.state.glob("tx-*")) + list((self.root / "apps/test").glob(".assets-*"))

    def update(self, patch):
        self.private(self.state / "upload", patch)
        result = self.command("update")
        self.assertEqual(result.returncode, 0, result.stderr)
        result = self.command("confirm")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.leftovers(), [])

    def refused(self, patch, reason=None):
        """Refused at its check, before any review, and nothing changed."""
        before = self.installed()
        self.private(self.state / "upload", patch)
        result = self.command("verify")
        self.assertEqual(result.returncode, 1, result.stdout)
        if reason:
            self.assertIn(reason, result.stderr)
        self.assertEqual(self.installed(), before)
        self.assertEqual(self.leftovers(), [])


class PatchTests(PatchFixture):
    def test_a_patch_installs_what_the_full_package_does(self):
        for files in (ASSETS, OTHER, None):
            with self.subTest(files=files and len(files), changed=files is not ASSETS):
                self.tearDown()
                self.setUp()
                new = self.package(self.v2, 2, files)
                patch = self.patch(new)
                self.assertLess(len(patch), new.stat().st_size // 2)
                self.update(patch)
                patched = self.installed()
                self.assertEqual(patched[0], self.v2)
                # The same update from its full package leaves the very same files.
                self.tearDown()
                self.setUp()
                self.private(self.state / "upload", self.package(self.v2, 2, files).read_bytes())
                self.assertEqual(self.command("update").returncode, 0)
                self.assertEqual(self.command("confirm").returncode, 0)
                self.assertEqual(self.installed(), patched)

    def test_asset_files_that_did_not_change_are_not_written_again(self):
        before = {p: p.stat() for p in self.assets.rglob("*")}
        fields, payload = parts(self.patch(self.package(self.v2, 2, ASSETS)))
        self.assertEqual(fields["assets"], "kept")
        self.assertEqual(len(payload), int(fields["head_size"]) + int(fields["segments_size"]))
        self.update(self.patch(self.package(self.v2, 2, ASSETS)))
        for path, was in before.items():
            now = path.stat()
            self.assertEqual((now.st_ino, now.st_mtime_ns), (was.st_ino, was.st_mtime_ns), path)

    def test_the_next_patch_applies_to_a_patched_version(self):
        second = self.package(self.v2, 2, ASSETS)
        self.update(self.patch(second))
        third = self.package(program(1, 60000, b"three"), 3, OTHER)
        self.update(self.patch(third, base=second))
        self.assertEqual(self.active.read_bytes(), program(1, 60000, b"three"))
        self.assertEqual((self.assets / "readme.txt").read_bytes(), OTHER["readme.txt"])

    def test_a_program_of_several_segments(self):
        size = 9 << 20
        old = program(2, size, b"old")
        new = old[:300000] + b"inserted" * 1000 + old[300000:6000000] + old[6050000:] + b"added" * 500
        self.install(old, 1)
        package = self.package(new, 2)
        patch = self.patch(package)
        fields, _ = parts(patch)
        self.assertGreater(int(fields["size"]), 2 * patch_package.SEGMENT)
        self.assertLess(len(patch), 200000)
        self.update(patch)
        self.assertEqual(self.active.read_bytes(), new)

    def test_only_the_version_it_was_made_from_takes_a_patch(self):
        new = self.package(self.v2, 2, ASSETS)
        other = self.package(program(1, 60000, b"other"), 1, ASSETS)
        self.refused(self.patch(new, base=other), b"not a patch of the installed version")
        self.refused(self.patch(new, base=new), b"not a patch of the installed version")
        # The installed program is not what its record says (the flash lost bytes).
        patch = self.patch(new)
        self.active.write_bytes(self.v1[:-1] + b"?")
        self.refused(patch, b"not a patch of the installed version")
        self.active.write_bytes(self.v1[:-1])
        self.refused(patch, b"not a patch of the installed version")

    def test_asset_files_that_are_not_as_installed_refuse_a_patch_that_keeps_them(self):
        patch = self.patch(self.package(self.v2, 2, ASSETS))

        def changed(path):
            path.write_bytes(b"other bytes")

        def linked(path):
            path.unlink()
            path.symlink_to("/etc/hostname")

        cases = {"changed": lambda: changed(self.assets / "readme.txt"),
                 "gone": lambda: (self.assets / "levels/empty").unlink(),
                 "one more": lambda: self.private(self.assets / "levels/more", b""),
                 "renamed": lambda: (self.assets / "readme.txt").rename(self.assets / "README.txt"),
                 "executable": lambda: (self.assets / "readme.txt").chmod(0o700),
                 "link": lambda: linked(self.assets / "readme.txt"),
                 "folder gone": lambda: self.assets.rename(self.dir / "elsewhere")}
        for label, damage in cases.items():
            with self.subTest(label=label):
                self.tearDown()
                self.setUp()
                patch = self.patch(self.package(self.v2, 2, ASSETS))
                damage()
                self.refused(patch, b"the installed files are not the patch's")
                # The full package puts it right.
                self.private(self.state / "upload", self.package(self.v2, 2, ASSETS).read_bytes())
                self.assertEqual(self.command("update").returncode, 0)
                self.assertEqual((self.assets / "readme.txt").read_bytes(), ASSETS["readme.txt"])

    def test_a_damaged_or_unsigned_patch_is_refused(self):
        patch = self.patch(self.package(self.v2, 2, OTHER))
        steps = [0, 5, 9, 14, 20, 300, 700, 1000, 1500, len(patch) // 2, len(patch) - 1]
        for at in steps:
            with self.subTest(at=at):
                self.refused(patch[:at] + bytes([patch[at] ^ 1]) + patch[at + 1:])
        for size in (0, 7, 16, 200, 700, 1200, len(patch) - 1):
            with self.subTest(size=size):
                self.refused(patch[:size])
        self.refused(patch + b"x")
        stranger = self.dir / "stranger.pem"
        self.assertEqual(run("openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:3072",
                             "-out", stranger).returncode, 0)
        self.refused(sign(stranger, *parts(patch)), b"invalid patch signature")
        with self.assertRaises(ValueError):  # nor does the tool sign another's package
            self.patch(self.package(self.v2, 2), key=stranger)

    def test_signed_but_malformed_patches_are_refused(self):
        fields, payload = parts(self.patch(self.package(self.v2, 2, OTHER)))
        head, body = int(fields["head_size"]), int(fields["segments_size"])
        base = int(fields["base_size"])
        offset, length, frame = struct.unpack(">III", payload[head:head + 12])
        rest = payload[head + 12:]

        def segment(*numbers):
            return payload[:head] + struct.pack(">III", *numbers) + rest

        cases = {
            "base beyond its end": (fields, segment(offset, base + 1, frame)),
            "base offset beyond its end": (fields, segment(base + 1, 0, frame)),
            "base range that wraps": (fields, segment(0xFFFFFFFF, 2, frame)),
            "another part of the base": (fields, segment(offset, length - 1, frame)),
            "no frame": (fields, segment(offset, length, 0)),
            "a frame that is too long": (fields, segment(offset, length, 0xFFFFFFFF)),
            "a frame cut short": (fields, segment(offset, length, frame - 1)),
            "a frame with more after it": (fields, segment(offset, length, frame + 1)),
            "a file larger than its frames": (dict(fields, size=int(fields["size"]) + 1), payload),
            "another file": (dict(fields, sha256=sha(b"")), payload),
            "another version": (dict(fields, version="v9"), payload),
            "another application": (dict(fields, app="other"), payload),
            "the manager": (dict(fields, app="manager"), payload),
            "assets it does not say": (dict(fields, assets="none"), payload),
            "segments of any size": (dict(fields, segments_size=body + 1), payload),
            "segments of no size": (dict(fields, segments_size=0), payload),
            "a head of any size": (dict(fields, head_size=head - 1), payload),
            "no installed version": (dict(fields, base_size=0, base_sha256=sha(b"")), payload),
            "a line more": (dict(fields, stored_more=1), payload),
            "an altered package manifest": (fields, payload[:60] + b"X" + payload[61:]),
        }
        for label, (lines, data) in cases.items():
            with self.subTest(label=label):
                self.refused(sign(self.key, lines, data))
        self.update(sign(self.key, fields, payload))  # and as it was, it installs

    def test_every_interrupted_step_restores_the_previous_version(self):
        for files in (ASSETS, OTHER, None):
            for step in ("candidate", "prepared", "backed-up-rename", "backed-up", "installed-rename", "installed"):
                with self.subTest(kept=files is ASSETS, assets=bool(files), step=step):
                    self.tearDown()
                    self.setUp()
                    before = self.installed()
                    patch = self.patch(self.package(self.v2, 2, files))
                    self.private(self.state / "upload", patch)
                    self.assertEqual(self.command("update", fault=step).returncode, 91)
                    result = self.command("recover")
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(self.installed(), before)
                    self.assertEqual(self.leftovers(), [])
                    self.update(patch)  # and the same patch installs afterwards
                    self.assertEqual(self.active.read_bytes(), self.v2)

    def test_a_confirmed_patch_survives_an_interruption(self):
        for step in ("confirmed", "recorded"):
            with self.subTest(step=step):
                self.tearDown()
                self.setUp()
                files = self.installed()[1]
                self.private(self.state / "upload", self.patch(self.package(self.v2, 2, ASSETS)))
                self.assertEqual(self.command("update").returncode, 0)
                self.assertEqual(self.command("confirm", fault=step).returncode, 91)
                self.assertEqual(self.command("recover").returncode, 0)
                self.assertEqual(self.installed()[:2], (self.v2, files))

    def test_the_release_check_applies_a_patch_with_the_cars_code(self):
        new = self.package(self.v2, 2, ASSETS)
        file = self.dir / "update.nbtd"
        file.write_bytes(self.patch(new))
        result = run(APPLY, file, self.public, new, self.base)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(b"assets=kept\n", result.stdout)
        self.assertNotEqual(run(APPLY, file, self.public, new, new).returncode, 0)
        self.assertNotEqual(run(APPLY, file, self.public, self.base, self.base).returncode, 0)


class PhonePatchTests(PatchFixture):
    """A paired phone that sends a patch, then the full package when asked."""

    def setUp(self):
        super().setUp()
        self.parent, child = socket.socketpair()
        self.parent.settimeout(5)
        self.daemon = subprocess.Popen([DAEMON, "--control-fd", str(child.fileno()), "--root", self.root],
                                       pass_fds=[child.fileno()], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        child.close()
        self.stream = self.parent.makefile("rb")
        self.addCleanup(self.close_daemon)
        self.assertEqual(self.ask("HELLO 1"), "HELLO\t1")
        self.phone = SoftwarePhone(self.tmp.name)
        self.host = self.ask("SESSION lo 0").split("\t")[1]
        self.phone.pair(self.ask, self.host)

    def close_daemon(self):
        if self.daemon.poll() is None:
            try:
                self.ask("QUIT")
            except OSError:
                self.daemon.kill()
        self.stream.close()
        self.parent.close()
        _, stderr = self.daemon.communicate(timeout=5)
        self.assertEqual(self.daemon.returncode, 0, stderr)

    def ask(self, line):
        self.parent.sendall(line.encode() + b"\n")
        return self.stream.readline().decode().rstrip("\n")

    def send(self, data):
        """The phone's last word on an upload: its /v1/status once checked."""
        status, _ = self.phone.request(self.host, "POST", "/v1/upload", data)
        self.assertEqual(status, 202)
        deadline = time.monotonic() + 10
        while True:
            reply = self.phone.request(self.host, "GET", "/v1/status")[1].decode().rstrip("\n").split("\t")
            if reply[1] != "waiting" or time.monotonic() > deadline:
                return reply[1:]
            time.sleep(0.02)

    def announce(self, event, count):
        reply = self.phone.request(self.host, "POST", "/v1/companion/event",
                                   f"manager\t{event}\t{count}\n".encode())
        self.assertEqual(reply, (200, b"OK\n"))

    def test_a_patch_is_reviewed_as_its_package_is(self):
        patch = self.patch(self.package(self.v2, 2, ASSETS))
        self.assertEqual(self.send(patch)[0], "verified")
        status = self.ask("STATUS").split("\t")
        self.assertEqual(status[:7], ["STATUS", "2", "test", "v1", "v2", "2", hashlib.sha256(patch).hexdigest()])
        # Its name and icon on the review: the installed ones, which stay.
        shown = (self.root / "state/manager/presentation").read_bytes()
        self.assertEqual(shown[8:40], hashlib.sha256(patch).digest())
        self.assertIn(b"Named by its files", shown)
        self.assertEqual(self.ask(f"APPROVE {status[6]} normal"), "OK installing")
        while self.ask("STATUS").split("\t")[1] == "3":
            time.sleep(0.02)
        # (An ARM fixture on this host: it cannot start, and the previous one comes back.)
        self.assertEqual(self.ask("STATUS").split("\t")[7], "Update failed; previous application restored")
        self.assertEqual(self.active.read_bytes(), self.v1)
        self.assertEqual(self.leftovers(), [])

    def test_a_patch_the_car_cannot_use_is_answered_with_a_request_for_the_full_package(self):
        new = self.package(self.v2, 2, ASSETS)
        patch = self.patch(new)
        wrong = self.patch(new, base=self.package(program(1, 60000, b"other"), 1))
        for label, data in (("another base", wrong), ("damaged", patch[:-1] + bytes([patch[-1] ^ 1])),
                            ("cut short", patch[:300]),
                            ("not installed here", patch.replace(b"app=test\n", b"app=none\n"))):
            with self.subTest(label=label):
                self.assertEqual(self.send(data), ["full", "Send the full package"])
                # Nothing of it on the car's screen, nothing left of it, and
                # the full package is taken at once.
                status = self.ask("STATUS").split("\t")
                self.assertEqual((status[1], status[2]), ("0", "-"), status)
                self.assertFalse((self.state / "upload").exists())
                self.assertFalse((self.root / "state/manager/session.upload").exists())
                self.assertEqual(self.send(new.read_bytes())[0], "verified")
                self.assertEqual(self.ask("CANCEL"), "OK")
                self.host = self.ask("SESSION lo 0").split("\t")[1]

    def test_update_all_goes_on_after_a_patch_that_did_not_fit(self):
        new = self.package(self.v2, 2, ASSETS)
        wrong = self.patch(new, base=self.package(program(1, 60000, b"other"), 1))
        self.announce("update-batch", 1)
        self.assertEqual(self.send(wrong), ["full", "Send the full package"])
        self.assertEqual(self.send(new.read_bytes())[0], "verified")
        self.assertEqual(self.ask("BATCH").split("\t")[2:], ["test|v1|v2|0|-|kept"])
        self.assertEqual(self.ask("CANCEL"), "OK")
        # And a patch that fits is one of the batch, as its package is.
        self.host = self.ask("SESSION lo 0").split("\t")[1]
        self.announce("update-batch", 1)
        self.assertEqual(self.send(self.patch(new))[0], "verified")
        status = self.ask("STATUS").split("\t")
        self.assertEqual(self.ask(f"APPROVE {status[6]} normal"), "OK installing")
        while self.ask("STATUS").split("\t")[1] == "3":
            time.sleep(0.02)
        self.assertEqual(self.ask("BATCH").split("\t")[2], "test|v1|v2|0|-|failed")  # an ARM fixture
        self.assertEqual(self.active.read_bytes(), self.v1)

    def test_an_update_run_counts_a_package_once(self):
        new = self.package(self.v2, 2, ASSETS)
        wrong = self.patch(new, base=self.package(program(1, 60000, b"other"), 1))
        self.announce("update-all", 2)
        self.assertEqual(self.send(wrong)[0], "full")
        self.assertEqual(self.send(new.read_bytes())[0], "verified")
        self.assertEqual(self.ask("STATUS").split("\t")[-1], "run:1:2")

    def test_a_cancel_while_a_patch_is_checked_is_a_cancel(self):
        new = self.package(self.v2, 2, ASSETS)
        self.assertEqual(self.send(self.patch(new))[0], "verified")
        self.assertEqual(self.ask("CANCEL"), "OK")
        self.assertEqual(self.phone.request(self.host, "GET", "/v1/status")[1].split(b"\t")[1], b"cancelled")


if __name__ == "__main__":
    import unittest
    unittest.main()
