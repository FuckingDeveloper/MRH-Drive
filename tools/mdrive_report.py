#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Summarise passive MDrive Monitor sessions without assigning CAN meanings."""
import argparse
from pathlib import Path
import re
import sys

NAMES = {"C72": "M_DriveTwo", "CF3": "M_DriveTwo2", "D05": "StateMDriveButtonMiko"}
START = re.compile(r"(\d{1,20}) MDRIVE START")
STATE = re.compile(r"\d{1,20} STATE ([0-4]) [0-9A-F]{4} dropped=(\d{1,10})")
NODE = re.compile(r"\d{1,20} NODE [0-9A-F]{4} 05\.[0-9A-F]{2}")
MESSAGE = re.compile(
    r"(\d{1,20}) MESSAGE ([0-9A-F]{4}>[0-9A-F]{4}) 05\.([0-9A-F]{2})\.(C72|CF3|D05) "
    r"op=([0-9A-F]) flags=\d{1,3} tag=\d{1,10} dropped=(\d{1,10}) ((?:[0-9A-F]{2}){0,4096})")
LINKS = ("detached", "registering", "refused", "lost", "up")


class Session:
    def __init__(self, number, start):
        self.start = start
        self.link = "unknown"
        self.up = False
        self.drops = None
        self.counts = dict.fromkeys(NAMES, 0)
        self.changes = dict.fromkeys(NAMES, 0)
        self.previous = {}
        print(f"Session {number}  start_ms={start}")

    def record(self, line, details):
        state = STATE.fullmatch(line)
        if state:
            self.link = LINKS[int(state[1])]
            self.up |= self.link == "up"
            self.drops = max(self.drops or 0, int(state[2]))
            if self.link != "up":
                self.previous.clear()
            print(line)
            return
        if NODE.fullmatch(line):
            return
        match = MESSAGE.fullmatch(line)
        if not match:
            raise ValueError("unexpected record")
        ts, route, instance, fid, op, drops, payload = match.groups()
        self.drops = max(self.drops or 0, int(drops))
        self.counts[fid] += 1
        key = (route, instance, fid, op)
        prev = self.previous.get(key)
        if payload == prev:
            return
        if prev is not None:
            self.changes[fid] += 1
        if len(self.previous) >= 1024 and key not in self.previous:
            raise ValueError("too many independent streams")
        self.previous[key] = payload
        if details:
            print(f"{int(ts)-self.start:+d}ms {route} 05.{instance}.{fid} op={op} "
                  f"{NAMES[fid]} {payload or '<empty>'}")

    def summary(self):
        print(f"link={self.link} dropped_max={self.drops if self.drops is not None else 'unknown'}")
        for fid, name in NAMES.items():
            print(f"{fid} {name} messages={self.counts[fid]} changes={self.changes[fid]}")
        if not self.up:
            print("No MOST link-up recorded.")
        if not any(self.counts.values()):
            print("No matching messages delivered. CAN presence remains unknown.")
        if self.drops:
            print("Incomplete capture: Bridge reported dropped records.")


def report(path, details=False):
    session = None
    number = 0
    with path.open("rb") as source:
        lineno = 0
        while True:
            raw = source.readline(8500)
            if not raw:
                break
            lineno += 1
            if not raw.endswith(b"\n"):
                raise ValueError(f"line {lineno}: truncated or oversized record")
            line = raw[:-1].rstrip(b"\r").decode("ascii")
            start = START.fullmatch(line)
            if start:
                if session:
                    session.summary()
                number += 1
                session = Session(number, int(start[1]))
            elif session:
                try:
                    session.record(line, details)
                except ValueError as exc:
                    raise ValueError(f"line {lineno}: {exc}") from exc
            else:
                raise ValueError("expected MDrive Monitor session header")
    if not session:
        raise ValueError("empty capture")
    session.summary()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--changes", action="store_true", help="show first and changed payloads")
    args = parser.parse_args()
    try:
        report(args.log, args.changes)
    except (OSError, ValueError) as error:
        sys.exit(f"mdrive: {error}")
