#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Exercise the Cocoa timer and live palette reload from a private workspace."""
import os
from pathlib import Path
import subprocess
import tempfile
import time


def wait_for(log, expected, count=1):
    for _ in range(60):
        if log.read_text().count(expected) >= count:
            return
        time.sleep(0.1)
    raise RuntimeError(f"Missing {expected}: {log.read_text()}")


def main():
    source = Path("tools/macos/drive.json").read_text()
    binary = Path("build/preview/mrh-preview").resolve()
    env = {k: v for k, v in os.environ.items() if not k.startswith(("NBT_", "MRH_"))}
    with tempfile.TemporaryDirectory() as work:
        config = Path(work) / "tools/macos/drive.json"
        log = Path(work) / "trace.log"
        config.parent.mkdir(parents=True)
        config.write_text(source)
        (config.parent / "art").symlink_to(Path("tools/macos/art").resolve(), target_is_directory=True)
        with log.open("w") as stream:
            proc = subprocess.Popen([binary], env=dict(env, MRH_TRACE="1"), cwd=work, stderr=stream)
            try:
                wait_for(log, "Frame ready: Night vision")
                wait_for(log, "F82 visible: turn 8")
                state = Path(work) / "build/preview/user-state/manager/dock"
                if not state.is_file() or state.read_text().splitlines() != [
                        "v1", "+android-auto", "+diagnostics", "+gauges"]:
                    raise RuntimeError("Missing or unexpected saved dock")
                wait_for(log, "Help visible: apple design / Night vision / Android Auto")
                wait_for(log, "·   Preview")
                config.write_text(source.replace("Night vision", "Live preview test"))
                wait_for(log, "Frame ready: Live preview test")
                wait_for(log, "Help visible: apple design / Live preview test")
                config.write_text("{")
                wait_for(log, "Invalid drive.json")
                previous = log.read_text().count("Frame ready: Night vision")
                config.write_text(source)
                wait_for(log, "Frame ready: Night vision", previous + 1)
            finally:
                proc.terminate()
                try:
                    proc.wait(timeout=4)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
        if proc.returncode:
            raise RuntimeError(log.read_text())
        print("Live palette checks passed. Cocoa draw callbacks:", log.read_text().count("Frame drawn:"))
        # Exercise the actual window startup path in a second process. Snapshots
        # launched in the same folder must neither see nor replace these preferences.
        theme, language = state.with_name("theme"), state.with_name("language")
        theme.write_text("orbit\n")
        language.write_text("ru\n")
        with log.open("w") as stream:
            proc = subprocess.Popen([binary], env=dict(env, MRH_TRACE="1"), cwd=work, stderr=stream)
            try:
                wait_for(log, "Help visible: Night vision / Night vision / Android Auto")
                wait_for(log, "·   ДЕМО")
            finally:
                proc.terminate()
                proc.wait(timeout=5)
        if proc.returncode:
            raise RuntimeError(log.read_text())
        shots = []
        for args in ([], ["0"], ["1"]):
            frame = Path(work) / "snapshot.png"
            subprocess.run([binary, "--snapshot", frame, *args], env=env, cwd=work,
                           stdout=subprocess.DEVNULL, check=True)
            shots.append(frame.read_bytes())
        assert shots[0] == shots[1] and shots[1] != shots[2]
        assert theme.read_text() == "orbit\n" and language.read_text() == "ru\n"
        print("Window restores Night vision. Snapshots stay isolated.")


if __name__ == "__main__":
    main()
