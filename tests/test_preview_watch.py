# SPDX-License-Identifier: MPL-2.0
"""Exercise the preview's input inventory without Cocoa or an installed SDK."""
import os
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest import mock

WATCH = Path(__file__).resolve().parents[1] / "tools/macos/watch.py"


class WatchTests(unittest.TestCase):
    def setUp(self):
        tree = tempfile.TemporaryDirectory()
        self.addCleanup(tree.cleanup)
        self.addCleanup(os.chdir, Path.cwd())
        os.chdir(tree.name)
        env = mock.patch.dict(os.environ, NBT_SDK_DIR="sdk")
        env.start()
        self.addCleanup(env.stop)
        self.revision = runpy.run_path(str(WATCH))["revision"]

    @staticmethod
    def write(name, body=""):
        path = Path(name)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(body)
        return path

    def test_build_inputs_and_generated_outputs(self):
        self.write("build/preview/obj/testing/src/sdk/settings.d",
                   "settings.o: src/sdk/settings.cpp include/nbt/settings.h \\\n"
                   " src/core/text.cpp src/storage/durable_text.cpp build/preview/orbit.inc\n"
                   "include/nbt/settings.h:\n")
        for path in ("src/sdk/settings.cpp", "include/nbt/settings.h", "src/core/text.cpp",
                     "src/storage/durable_text.cpp", "tools/lvgl-neon.mk", "stamp.mk", "tools/macos/window.mm"):
            with self.subTest(path=path):
                file = self.write(path)
                before = self.revision()
                os.utime(file, (10, 10))
                self.assertNotEqual(before, self.revision())
        before = self.revision()
        self.write("build/preview/user-state/manager/theme", "orbit")
        self.write("build/preview/orbit.inc")
        self.write("build/preview/obj/test.o")
        self.assertEqual(before, self.revision())

    def test_dependency_changes_after_a_rebuild(self):
        header = self.write("include/nbt/other.h")
        self.assertNotIn(header, self.revision())
        self.write("build/preview/obj/test.d", "test.o: include/nbt/other.h\n")
        self.assertIn(header, self.revision())
        header.unlink()
        self.assertNotIn(header, self.revision())
