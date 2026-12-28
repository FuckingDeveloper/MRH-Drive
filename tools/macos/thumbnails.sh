#!/bin/bash
# SPDX-License-Identifier: MPL-2.0
# Run from the project root after building the preview. Only regeneration needs ImageMagick.
set -euo pipefail
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
unset NBT_SIM_ROOT NBT_SIM_APPS MRH_STOCK
export NBT_SIM_FRAME=1440x540 NBT_LANGUAGE=en NBT_THEME=apple
for key in {0..7}; do
    build/preview/mrh-preview --snapshot "$out/$key.png" "$key"
done
magick "$out"/{0..7}.png -resize 384x144 -append -strip tools/macos/art/thumbnails.png
