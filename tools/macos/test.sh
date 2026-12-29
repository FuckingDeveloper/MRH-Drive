#!/bin/bash
# SPDX-License-Identifier: MPL-2.0
# Run from the repository root after building the preview.
set -euo pipefail
bin=build/preview/mrh-preview
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
export NBT_SIM_FRAME=1440x540 NBT_LANGUAGE=en NBT_THEME=apple NBT_SIM_APPS='media-player|Playing,test'
unset NBT_SIM_ROOT MRH_STOCK
"$bin" --snapshot "$out/home.png"
"$bin" --snapshot "$out/focus.png" d
"$bin" --snapshot "$out/settings.png" o
"$bin" --snapshot "$out/home-again.png" da
cmp "$out/home.png" "$out/home-again.png"
"$bin" --snapshot "$out/right.png" '>'
"$bin" --snapshot "$out/right-left.png" '><'
"$bin" --snapshot "$out/from-settings.png" ob
"$bin" --snapshot "$out/back-home.png" 'obb'
cmp "$out/focus.png" "$out/right.png"
cmp "$out/home.png" "$out/right-left.png"
cmp "$out/from-settings.png" "$out/back-home.png"
"$bin" --snapshot "$out/stock.png" t
MRH_STOCK=1 "$bin" --snapshot "$out/initial-stock.png"
cmp "$out/stock.png" "$out/initial-stock.png"
"$bin" --snapshot "$out/reverted.png" tt
cmp "$out/home.png" "$out/reverted.png"
"$bin" --snapshot "$out/sections.png" ae
"$bin" --snapshot "$out/sections-return.png" aeeb
cmp "$out/sections.png" "$out/sections-return.png"
"$bin" --snapshot "$out/theme.png" aeee
"$bin" --snapshot "$out/theme-reverted.png" aeeett
cmp "$out/theme.png" "$out/theme-reverted.png"
"$bin" --snapshot "$out/stock-sections.png" aet
if cmp -s "$out/sections.png" "$out/stock-sections.png"; then
    echo "Missing settings theme" >&2
    exit 1
fi
for other in focus settings stock; do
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
unset NBT_SIM_APPS
"$bin" --snapshot "$out/demo.png"
"$bin" --snapshot "$out/demo-focus.png" d
if cmp -s "$out/demo.png" "$out/demo-focus.png"; then
    echo "Demo did not respond to navigation" >&2
    exit 1
fi
"$bin" --snapshot "$out/demo-return.png" da
cmp "$out/demo.png" "$out/demo-return.png"
"$bin" --snapshot "$out/demo-tabs.png" ddddd
"$bin" --snapshot "$out/demo-settings.png" dddddd
if cmp -s "$out/demo-tabs.png" "$out/demo-settings.png"; then
    echo "Header controls lack distinct focus" >&2
    exit 1
fi
themes=(apple aurum orbit slate mint nimbus vector84 horizon)
for key in "${!themes[@]}"; do
    "$bin" --snapshot "$out/$key.png" "$key"
    NBT_THEME="${themes[$key]}" "$bin" --snapshot "$out/by-name.png"
    cmp "$out/$key.png" "$out/by-name.png"
    "$bin" --snapshot "$out/roundtrip.png" "${key}><tt"
    cmp "$out/$key.png" "$out/roundtrip.png"
    if [[ $key != 0 ]] && cmp -s "$out/0.png" "$out/$key.png"; then
        echo "Missing design ${themes[$key]}" >&2
        exit 1
    fi
done
for key in + g x v k p r w ww www; do
    "$bin" --snapshot "$out/drive.png" "2$key"
    if cmp -s "$out/2.png" "$out/drive.png"; then
        echo "No Orbit telemetry change for $key" >&2
        exit 1
    fi
done
"$bin" --snapshot "$out/restored.png" '2+-xxwwww'
cmp "$out/2.png" "$out/restored.png"
# The F82 LCD replaces digital speed, independently of the launcher theme.
cluster() {
    "$bin" --cluster-snapshot "$out/$1.png" "y$2" | grep -F "$3"
}
cluster right '' 'source=1 state=1 turn=8 metres=348'
cluster left ']' 'turn=7 metres=220'
cluster uturn ']]]' 'turn=11 metres=150'
cluster bridge 'c' 'source=2 state=1 turn=8 metres=348'
cluster factory 'f' 'source=0 state=6 turn=0 metres=0'
cluster no-signal 'l' 'state=5 turn=0 metres=0'
cluster restored-link 'll' 'state=1 turn=8 metres=348'
cluster rerouting 'i' 'state=2 turn=0 metres=0'
cluster idle 'z' 'state=0 turn=0 metres=0'
cluster night '2' 'state=1 turn=8 metres=348'
for key in bridge restored-link night; do cmp "$out/right.png" "$out/$key.png"; done
for key in right left idle; do
    # Compare everything above the lower LCD at the same speed and RPM.
    # sips interprets offset 0,0 as a centered crop on macOS.
    sips -c 800 3198 --cropOffset 1 1 "$out/$key.png" --out "$out/$key-top.png" >/dev/null
done
for key in left idle; do
    cmp "$out/right-top.png" "$out/$key-top.png"
    if cmp -s "$out/right.png" "$out/$key.png"; then
        echo "Missing F82 LCD change for $key" >&2
        exit 1
    fi
done
echo "Preview checks passed"
