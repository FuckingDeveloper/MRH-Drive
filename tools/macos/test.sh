#!/bin/bash
# SPDX-License-Identifier: MPL-2.0
# Run from the repository root after building the preview.
set -euo pipefail
bin=build/preview/mrh-preview
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
export NBT_SIM_FRAME=1440x540 NBT_LANGUAGE=en NBT_THEME=bmw NBT_SIM_APPS='media-player|Playing,test'
unset NBT_SIM_ROOT
"$bin" --snapshot "$out/home.png"
"$bin" --snapshot "$out/focus.png" d
"$bin" --snapshot "$out/settings.png" o
"$bin" --snapshot "$out/home-again.png" da
cmp "$out/home.png" "$out/home-again.png"
for other in focus settings; do
    if cmp -s "$out/home.png" "$out/$other.png"; then
        echo "No visual change for $other" >&2
        exit 1
    fi
done
for size in 1440x540 1280x480 720x270; do
    NBT_SIM_FRAME=$size "$bin" --snapshot "$out/$size.png"
    actual=$(sips -g pixelWidth -g pixelHeight "$out/$size.png" | awk '/pixelWidth/{w=$2} /pixelHeight/{print w "x" $2}')
    [[ $actual == "$size" ]]
done
if NBT_SIM_FRAME=1x1 "$bin" --snapshot "$out/bad.png" || "$bin" --snapshot "$out/bad.png" '?'; then
    echo "Expected invalid arguments to fail" >&2
    exit 1
fi
echo "Preview checks passed"
