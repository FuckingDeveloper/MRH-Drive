#!/bin/bash
# SPDX-License-Identifier: MPL-2.0
# Bake the shared 2x artwork and its two different menu safe areas.
set -euo pipefail
mkdir -p build
clang++ -O2 -std=c++11 -fobjc-arc -framework Cocoa -framework CoreImage tools/export_orbit.mm -o build/export-orbit
build/export-orbit
build/export-orbit menu
build/export-orbit list
for name in orbit orbit-menu orbit-list; do
    magick "build/$name.png" -depth 8 BGRA:- | zstd -18 -f -o "art/$name.bgra.zst"
done
