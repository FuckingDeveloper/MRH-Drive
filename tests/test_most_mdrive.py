# SPDX-License-Identifier: MPL-2.0
"""MDrive-only package policy and capture reports."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class MDriveTests(unittest.TestCase):
    def test_signed_monitor_only_grants_the_three_receivers(self):
        with tempfile.TemporaryDirectory() as name:
            path = Path(name)
            key = path / "test.pem"
            app = path / "fixture"
            package = path / "monitor.nbt"
            subprocess.run(["openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt",
                            "rsa_keygen_bits:3072", "-out", key], check=True, capture_output=True)
            # Same synthetic ARM header as test_package. Not a runnable binary.
            elf = bytearray(128)
            elf[:7] = b"\x7fELF\x01\x01\x01"
            elf[16:20] = b"\x02\x00\x28\x00"
            app.write_bytes(elf)
            subprocess.run([sys.executable, "tools/package.py", "@apps/most-monitor/mdrive.args",
                            "--version", "test", "--sequence", "1", "--key", key,
                            "--output", package, app], cwd=ROOT, check=True)
            data = package.read_bytes()
            magic, length, siglen, _ = struct.unpack(">8sIIQ", data[:24])
            self.assertEqual((magic, siglen), (b"NBTMGR2\n", 384))
            lines = data[24:24 + length].decode("ascii").splitlines()
            self.assertIn("app=mdrive-monitor", lines)
            self.assertEqual([x for x in lines if x.startswith("bridge")], [
                "bridge=1.1", "bridge-uses=most", "bridge-optional=status",
                "bridge-most=rx:05.*.C72,rx:05.*.CF3,rx:05.*.D05"])
            self.assertEqual([x for x in lines if x.startswith("setting=")],
                             ["setting=mdrive|MDrive view|counts|counts,c72,cf3,d05"])

    def report(self, content):
        with tempfile.TemporaryDirectory() as name:
            log = Path(name) / "most-capture.log"
            log.write_text(content)
            return subprocess.run([sys.executable, ROOT / "tools/mdrive_report.py",
                                   "--changes", log], capture_output=True, text=True)

    def test_separates_sessions_and_directions(self):
        message = "102 MESSAGE 0101>5011 05.00.C72 op=C flags=0 tag=7 dropped=2 "
        result = self.report("100 MDRIVE START\n101 STATE 4 5011 dropped=0\n"
                             + (message + "FF\n") * 2 + message + "00\n"
                             + message.replace("op=C", "op=1") + "\n"
                             + message.replace("0101>5011", "5011>0101") + "AA\n"
                             + "300 MDRIVE START\n301 STATE 0 0000 dropped=0\n")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("C72 M_DriveTwo messages=5 changes=1", result.stdout)
        self.assertEqual(result.stdout.count("M_DriveTwo FF"), 1)
        self.assertIn("M_DriveTwo <empty>", result.stdout)
        self.assertIn("Incomplete capture", result.stdout)
        self.assertIn("No MOST link-up", result.stdout)
        self.assertIn("CAN presence remains unknown", result.stdout)

    def test_incomplete_or_unrelated_log_is_not_an_empty_result(self):
        for log in ("", "123 STATE 4 0100 dropped=0\n", "5 MDRIVE START\n6 MESSAGE",
                    "5 MDRIVE START\n" + "0" * 8500 + "\n"):
            self.assertNotEqual(self.report(log).returncode, 0)
