#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Pack the fixed Orbit texture into the GUI. No resource path on the car."""
from pathlib import Path
import sys
from tempfile import NamedTemporaryFile

source, out = map(Path, sys.argv[1:])
data = source.read_bytes()
if not data.startswith(b'\x28\xb5\x2f\xfd') or len(data) > 4 * 1024 * 1024:
    raise SystemExit('Expected a Zstandard frame, at most 4 MiB')
with NamedTemporaryFile('w', dir=out.parent, delete=False) as stream:
    tmp = Path(stream.name)
    for at in range(0, len(data), 24):
        stream.write(','.join(str(c) for c in data[at:at + 24]) + ',\n')
tmp.replace(out)
