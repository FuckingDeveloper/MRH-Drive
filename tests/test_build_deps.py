# SPDX-License-Identifier: MPL-2.0
"""What an object is built again for: the SDK's headers too, which the compiler takes for system
headers (-idirafter). Without them a new SDK left the GUI with the old size of the SDK's classes."""
import os
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
BUILD = Path(os.environ.get("NBT_BUILD_DIR", ROOT / "build"))


class BuildDependencies(unittest.TestCase):
    def test_an_sdk_header_builds_the_gui_again(self):
        listed = (BUILD / "obj/host/src/gui/screen_window_kd.d").read_text()
        self.assertIn("include/nbt/app/video_kd.hpp", listed)

    def test_every_rule_lists_them(self):
        makefile = (ROOT / "Makefile").read_text().replace("ignores -MMD/-MP", "")
        self.assertNotIn("-MMD", makefile)


if __name__ == "__main__":
    unittest.main()
