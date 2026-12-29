#!/bin/bash
# SPDX-License-Identifier: MPL-2.0
# Bake the shared 2x artwork and its two different menu safe areas.
set -euo pipefail
mkdir -p build
clang++ -O2 -std=c++11 -fobjc-arc -Iinclude -framework Cocoa -framework CoreImage tools/export_orbit.mm -o build/export-orbit
for count in 0 1 2; do
    build/export-orbit "$count"
done
# Independent Zstd frames keep the panorama once and let the decoder pick
# one bottom strip directly, without allocating space for the other two.
{
    magick build/orbit-0.png -crop 1440x408+0+0 -depth 8 BGRA:- | zstd -18 -c
    for count in 0 1 2; do
        magick "build/orbit-$count.png" -crop 1440x132+0+408 -depth 8 BGRA:- | zstd -18 -c
    done
} > build/orbit.bgra.zst
mv build/orbit.bgra.zst art/orbit.bgra.zst
build/export-orbit menu
build/export-orbit list
for name in orbit-menu orbit-list; do
    magick "build/$name.png" -depth 8 BGRA:- | zstd -18 -f -o "art/$name.bgra.zst"
done
