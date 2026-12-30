# SPDX-License-Identifier: MPL-2.0
import os
from pathlib import Path
import select
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time
import unittest

BUILD = Path(os.environ.get("NBT_BUILD_DIR", Path(__file__).resolve().parents[1] / "build"))


class MonitorTests(unittest.TestCase):
    def launch(self, get="off", managed=False, health=False, directory=None,
               mdrive=None, status=False):
        left, right = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
        self.addCleanup(left.close)
        self.addCleanup(right.close)
        # Darwin's default local datagrams cap out below a full Bridge record.
        if sys.platform == "darwin":
            left.setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, 16384)
            right.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 65536)
        env = dict(os.environ, NBT_MOST_FD="6", NBT_SETTING_GET=get,
                   NBT_LAUNCH="check" if health else "user")
        mapping = [(right.fileno(), 6)]
        env.pop("NBT_SETTING_MDRIVE", None)
        env.pop("NBT_STATUS_FD", None)
        if mdrive is not None:
            env["NBT_SETTING_MDRIVE"] = mdrive
        if status:
            self.status = tempfile.NamedTemporaryFile()
            self.addCleanup(self.status.close)
            mapping.append((self.status.fileno(), 5))
            env["NBT_STATUS_FD"] = "5"
        args = []
        if managed:
            if directory is None:
                temp = tempfile.TemporaryDirectory()
                self.addCleanup(temp.cleanup)
                directory = temp.name
            env["NBT_DATA_DIR"] = str(directory)
            read, write = os.pipe()
            lease = os.open(Path(directory) / "lease", os.O_RDWR | os.O_CREAT, 0o600)
            self.addCleanup(os.close, read)
            self.addCleanup(os.close, write)
            self.addCleanup(os.close, lease)
            mapping += [(write, 3), (lease, 4)]
            args = ["--ready-fd", "3", "--lease-fd", "4"]
            self.ready = read
            self.capture = Path(directory) / "most-capture.log"
        # Run the fd setup in an exec'd interpreter, avoiding preexec_fn.
        wrapper = """import fcntl, os, sys
pairs = %r
copies = [(fcntl.fcntl(a, fcntl.F_DUPFD_CLOEXEC, 20), b) for a, b in pairs]
for a, b in copies:
    os.dup2(a, b)
os.execv(sys.argv[1], sys.argv[1:])
""" % mapping
        process = subprocess.Popen(["python3", "-c", wrapper, str(BUILD / "most-monitor"), *args],
                                   env=env, pass_fds=tuple(a for a, _ in mapping),
                                   stdout=subprocess.PIPE, stderr=subprocess.PIPE)

        def cleanup():
            if process.poll() is None:
                process.terminate()
            process.communicate(timeout=3)
        self.addCleanup(cleanup)
        left.settimeout(2)
        return process, left

    @staticmethod
    def state(link=4):
        return struct.pack("<BBBBBBHI", 1, 1, 0, 0, link, 0, 0x5011, 0)

    @staticmethod
    def registry():
        return struct.pack("<BBBBIHH", 1, 2, 0, 0, 1, 0x101, 0x500)

    @staticmethod
    def message(function, data=b"", block=5, instance=0, op=12, drops=0):
        return struct.pack("<BBBBHHBBHIIHH", 1, 3, 0, op, 0x101, 0x5011, block, instance,
                           function, 7, drops, len(data), 0) + data

    def wait_label(self, expected):
        path = Path(self.status.name)
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            label = path.read_bytes()
            if label.partition(b" ")[2] == expected + b"\n":
                self.assertLessEqual(len(expected), 24)
                return
            time.sleep(0.02)
        self.fail(f"expected {expected!r}, got {label!r}")

    def test_mdrive_counts_and_raw_capture_are_receive_only(self):
        process, sock = self.launch(managed=True, mdrive="counts", status=True)
        self.wait_label(b"MOST detached")
        sock.send(self.state())
        sock.send(self.registry())
        sock.send(self.message(0xC72, b"\x00\xff", instance=9, drops=3))
        sock.send(self.message(0xC72, b"\x00\xff", instance=9, drops=3))
        sock.send(self.message(0xCF3, b"\xab", op=1))
        sock.send(self.message(0xD05))
        sock.send(self.message(0xC72, b"secret", block=0x24))
        sock.send(self.message(0xC6F, b"secret"))
        self.wait_label(b"C72:2 CF3:1 D05:1")
        self.assertFalse(select.select([sock], [], [], 0.1)[0])
        process.terminate()
        _, error = process.communicate(timeout=3)
        self.assertEqual(process.returncode, 0, error)
        log = self.capture.read_text()
        self.assertIn("MDRIVE START", log)
        self.assertIn("NODE 0101 05.00", log)
        self.assertEqual(log.count(" MESSAGE "), 4)
        self.assertIn("05.09.C72 op=C flags=0 tag=7 dropped=3 00FF", log)
        self.assertIn("05.00.CF3 op=1 flags=0 tag=7 dropped=0 AB", log)
        self.assertIn("05.00.D05 op=C flags=0 tag=7 dropped=0 \n", log)
        self.assertNotIn("GET ", log)
        tool = Path(__file__).resolve().parents[1] / "tools/mdrive_report.py"
        report = subprocess.run([sys.executable, tool, "--changes", self.capture],
                                capture_output=True, check=True, text=True)
        self.assertIn("C72 M_DriveTwo messages=2 changes=0", report.stdout)
        self.assertIn("D05 StateMDriveButtonMiko messages=1 changes=0", report.stdout)
        self.assertIn("dropped_max=3", report.stdout)

    def test_mdrive_saturates_display_only(self):
        process, sock = self.launch(managed=True, mdrive="counts", status=True)
        sock.send(self.state())
        for fid in (0xC72, 0xCF3, 0xD05):
            for _ in range(1001):
                sock.send(self.message(fid))
        self.wait_label(b"C72:1k+ CF3:1k+ D05:1k+")
        process.terminate()
        _, error = process.communicate(timeout=3)
        self.assertEqual(process.returncode, 0, error)
        self.assertEqual(self.capture.read_text().count(" MESSAGE "), 3003)

    def test_mdrive_preview_full_log_and_reconnect(self):
        process, sock = self.launch(managed=True, mdrive="cf3", status=True)
        sock.send(self.state())
        sock.send(self.message(0xC72, b"\x09"))
        data = bytes(range(256)) * 16
        sock.send(self.message(0xCF3, data, instance=1))
        self.wait_label(b"CF3.01 C 00010203040506+")
        self.assertIn(data.hex().upper(), self.capture.read_text())
        sock.send(self.state(3))
        self.wait_label(b"MOST link lost")
        sock.send(self.state())
        self.wait_label(b"CF3 waiting")
        sock.send(self.message(0xCF3))
        self.wait_label(b"CF3.00 C empty")
        self.assertIsNone(process.poll())

    def test_mdrive_health_and_missing_status(self):
        check, _ = self.launch(managed=True, health=True, mdrive="c72")
        self.assertTrue(select.select([self.ready], [], [], 2)[0])
        self.assertFalse(self.capture.exists())
        check.terminate()
        check.communicate(timeout=3)
        process, sock = self.launch(managed=True, mdrive="d05")
        sock.send(self.state())
        sock.send(self.message(0xD05, b"\x80"))
        self.assertTrue(select.select([self.ready], [], [], 2)[0])
        self.assertEqual(os.read(self.ready, 1), b"R")
        self.assertTrue(select.select([self.ready], [], [], 2)[0])
        self.assertIn("05.00.D05 op=C flags=0 tag=7 dropped=0 80", self.capture.read_text())
        self.assertIsNone(process.poll())

    def test_mdrive_rejects_get_unknown_view_and_truncated_message(self):
        for view, get in (("bad", "off"), ("counts", "gear"), ("d05", "speed")):
            process, _ = self.launch(get=get, mdrive=view)
            process.communicate(timeout=3)
            self.assertEqual(process.returncode, 2)
        process, sock = self.launch(mdrive="counts")
        sock.send(self.message(0xD05, b"\x03")[:-1])
        output, _ = process.communicate(timeout=3)
        self.assertEqual(process.returncode, 1)
        self.assertEqual(output, b"")

    def test_passive_records_without_commands(self):
        process, sock = self.launch()
        sock.send(self.state())
        sock.send(self.registry())
        sock.send(struct.pack("<BBBBHHBBHIIHH", 1, 3, 0, 12, 0x101, 0x5011,
                              5, 0, 0x621, 7, 0, 2, 0) + b"\x12\x34")
        sock.settimeout(0.2)
        with self.assertRaises(socket.timeout):
            sock.recv(100)
        process.send_signal(signal.SIGTERM)
        output, error = process.communicate(timeout=3)
        self.assertEqual(process.returncode, 0, error)
        self.assertIn(b"STATE 4 5011 dropped=0", output)
        self.assertIn(b"NODE 0101 05.00", output)
        self.assertIn(b"05.00.621 op=C flags=0 tag=7 dropped=0 1234", output)

    def test_get_once_after_both_state_and_registry(self):
        process, sock = self.launch(get="speed")
        sock.send(self.registry())
        sock.send(self.state())
        request = sock.recv(100)
        self.assertEqual(request, struct.pack("<BBBBHHBBHIIHH", 1, 0x81, 0, 1,
                                              0, 0, 5, 0, 0x621, 0, 1, 0, 0))
        sock.send(self.state())
        sock.send(self.registry())
        sock.settimeout(0.2)
        with self.assertRaises(socket.timeout):
            sock.recv(100)
        process.terminate()
        process.communicate(timeout=3)
        self.assertEqual(process.returncode, 0)

    def test_health_heartbeats_without_capture(self):
        process, _ = self.launch(managed=True, health=True)
        self.assertTrue(select.select([self.ready], [], [], 2)[0])
        self.assertEqual(os.read(self.ready, 1), b"R")
        self.assertFalse(self.capture.exists())
        process.terminate()
        process.communicate(timeout=3)
        self.assertEqual(process.returncode, 0)

    def test_managed_capture_and_symlink_rejection(self):
        process, sock = self.launch(managed=True)
        self.assertTrue(select.select([self.ready], [], [], 2)[0])
        sock.send(self.state())
        sock.settimeout(0.2)
        with self.assertRaises(socket.timeout):
            sock.recv(100)
        process.terminate()
        process.communicate(timeout=3)
        self.assertEqual(process.returncode, 0)
        self.assertIn("STATE 4", self.capture.read_text())
        self.assertEqual(self.capture.stat().st_mode & 0o777, 0o600)
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory) / "target"
            target.write_text("preserve")
            (Path(directory) / "most-capture.log").symlink_to(target)
            other, _ = self.launch(managed=True, directory=directory)
            other.communicate(timeout=3)
            self.assertEqual(other.returncode, 1)
            self.assertEqual(target.read_text(), "preserve")

    def test_malformed_record_and_setting_rejected(self):
        process, sock = self.launch()
        sock.send(self.state() + b"extra")
        process.communicate(timeout=3)
        self.assertEqual(process.returncode, 1)
        other, _ = self.launch(get="arbitrary")
        other.communicate(timeout=3)
        self.assertEqual(other.returncode, 2)

    def test_full_capture_stops_without_appending(self):
        process, sock = self.launch(managed=True)
        self.assertTrue(select.select([self.ready], [], [], 2)[0])
        with self.capture.open("r+b") as output:
            output.truncate(16 * 1024 * 1024)
        sock.send(self.state())
        process.communicate(timeout=3)
        self.assertEqual(process.returncode, 1)
        self.assertEqual(self.capture.stat().st_size, 16 * 1024 * 1024)


if __name__ == "__main__":
    unittest.main()
