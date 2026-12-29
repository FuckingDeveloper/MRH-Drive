#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Keep the last working preview open while incremental C++ builds run."""
import os
from pathlib import Path
import subprocess
import sys
import time


def revision():
    sdk = Path(os.environ["NBT_SDK_DIR"])
    paths = [Path("tools/simulator.cpp"), Path("Makefile"),
             Path("art/orbit.bgra.zst"), Path("art/orbit-menu.bgra.zst"), Path("art/orbit-list.bgra.zst")]
    for folder in (Path("tools/macos"), Path("src/gui"), Path("include/nbt/gui"), Path("src/model"), Path("include/nbt/model"),
                   sdk / "ui", sdk / "include/nbt/ui"):
        paths.extend(p for p in folder.rglob("*")
                     if p.suffix in {".c", ".cpp", ".mm", ".h", ".hpp", ".inc", ".mk", ".png"})
    result = {}
    for path in paths:
        try:
            result[path] = path.stat().st_mtime_ns
        except FileNotFoundError:
            pass
    return result


def stop(window):
    if window.poll() is None:
        window.terminate()
        try:
            window.wait(timeout=3)
        except subprocess.TimeoutExpired:
            window.kill()
            window.wait()


def preference_stamp(key):
    try:
        entry = (Path("build/preview/user-state/manager") / key).stat()
        return entry.st_ino, entry.st_mtime_ns
    except FileNotFoundError:
        return None


def main():
    binary = "build/preview/mrh-preview"
    # Explicit launch options apply until the user picks a different value.
    env = os.environ.copy()
    theme = preference_stamp("theme")
    language = preference_stamp("language")
    previous = revision()
    window = subprocess.Popen([binary])
    try:
        while window.poll() is None:
            time.sleep(0.5)
            if revision() == previous:
                continue
            time.sleep(0.2)
            previous = revision()
            print("Rebuilding the local preview…", flush=True)
            result = subprocess.run(["nice", "make", "-j", sys.argv[1], "-s", "-f",
                                     "tools/macos/preview.mk", "preview"])
            if window.poll() is not None:
                break
            if result.returncode:
                print("Build failed. Save an edit to retry.", file=sys.stderr)
                continue
            stop(window)
            if preference_stamp("theme") != theme:
                env.pop("NBT_THEME", None)
                env.pop("MRH_STOCK", None)
            if preference_stamp("language") != language:
                env.pop("NBT_LANGUAGE", None)
            window = subprocess.Popen([binary], env=env)
        return window.wait()
    except KeyboardInterrupt:
        return 0
    finally:
        stop(window)


if __name__ == "__main__":
    sys.exit(main())
