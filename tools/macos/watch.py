#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Keep the last working preview open while incremental C++ builds run."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
import time


def linked_inputs():
    """Read the first rule of each Clang dependency file, skipping -MP stubs."""
    paths = set()
    output = Path("build/preview")
    absolute = output.absolute()
    for depfile in (output / "obj").rglob("*.d"):
        try:
            rule = depfile.read_text().replace("\\\n", " ").partition("\n")[0]
            names = shlex.split(rule.partition(":")[2])
        except (OSError, ValueError):
            continue  # a concurrent build may be replacing this file
        for name in names:
            path = Path(name)
            if output not in path.parents and absolute not in path.parents:
                paths.add(path)
    return paths


def revision(linked=None):
    sdk = Path(os.environ["NBT_SDK_DIR"])
    paths = [Path("tools/simulator.cpp"), Path("Makefile"),
             Path("art/orbit.bgra.zst"), Path("art/orbit-menu.bgra.zst"), Path("art/orbit-list.bgra.zst")]
    for folder in (Path("tools/macos"), Path("src/gui"), Path("include/nbt/gui"), Path("src/model"), Path("include/nbt/model"),
                   sdk / "ui", sdk / "include/nbt/ui"):
        paths.extend(p for p in folder.rglob("*")
                     if p.suffix in {".c", ".cpp", ".mm", ".h", ".hpp", ".inc", ".mk", ".png"})
    paths.extend(linked_inputs() if linked is None else linked)
    guest = Path(os.environ.get("MRH_ECOSYSTEM_DIR", "../MRH-Ecosystem"))
    if (guest / "include/mrh/screen.hpp").is_file():
        paths.extend([guest / "CMakeLists.txt", guest / "apps/service.cpp", guest / "tools/font.py"])
        for folder in ("include", "src"):
            paths.extend(p for p in (guest / folder).rglob("*") if p.suffix in {".hpp", ".cpp"})
    paths.extend([Path("stamp.mk"), Path("tools/lvgl-neon.mk")])
    result = {}
    for path in set(paths):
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
    linked = linked_inputs()
    previous = revision(linked)
    window = subprocess.Popen([binary])
    try:
        while window.poll() is None:
            time.sleep(0.5)
            if revision(linked) == previous:
                continue
            time.sleep(0.2)
            previous = revision(linked)
            print("Rebuilding the local preview…", flush=True)
            result = subprocess.run(["nice", "make", "-j", sys.argv[1], "-s", "-f",
                                     "tools/macos/preview.mk", "preview"])
            if window.poll() is not None:
                break
            if result.returncode:
                print("Build failed. Save an edit to retry.", file=sys.stderr)
                continue
            # Refresh the dependency graph only after a build. Keep earlier
            # timestamps on existing inputs so edits during make still trigger.
            rebuilt = linked_inputs()
            if rebuilt != linked:
                current = revision(rebuilt)
                for path in linked - rebuilt:
                    if path not in current:
                        previous.pop(path, None)
                for path in rebuilt - linked:
                    if path in current:
                        previous.setdefault(path, current[path])
                linked = rebuilt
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
