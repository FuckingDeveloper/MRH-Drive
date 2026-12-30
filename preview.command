#!/bin/bash
# SPDX-License-Identifier: MPL-2.0
set -euo pipefail
cd "$(dirname "$0")"
if [[ $(uname -s) != Darwin ]]; then
    echo "This preview uses macOS Cocoa. On Linux use make run-simulator." >&2
    exit 1
fi
jobs=$(nproc 2>/dev/null || sysctl -n hw.ncpu)
ref=$(cat sdk.ref)
sdk=${NBT_SDK_DIR:-"$PWD/../sdk"}
if [[ -z ${NBT_SDK_DIR:-} && $(git -C "$sdk" rev-parse HEAD 2>/dev/null || true) != "$ref" ]]; then
    sdk="$PWD/build/preview-sdk-$ref"
    if [[ ! -d "$sdk/.git" ]]; then
        mkdir -p build
        git clone --no-checkout https://github.com/NBTFoundry/sdk.git "$sdk"
        git -C "$sdk" checkout --detach "$ref"
    fi
fi
if [[ $(git -C "$sdk" rev-parse HEAD) != "$ref" ]]; then
    echo "Expected SDK at $ref. Set NBT_SDK_DIR to a matching checkout." >&2
    exit 1
fi
for module in lvgl EGL-Registry OpenGL-Registry; do
    path="third_party/$module"
    if [[ ! -e "$sdk/$path/.git" ]]; then
        git -C "$sdk" -c url.https://github.com/.insteadOf=git@github.com: \
            submodule update --init --depth 1 "$path"
    fi
    if [[ $(git -C "$sdk/$path" rev-parse HEAD) != "$(git -C "$sdk" rev-parse "HEAD:$path")" ]]; then
        echo "Unexpected SDK dependency revision at $sdk/$path" >&2
        exit 1
    fi
done
# The dashboard texture uses the same pinned Zstandard decoder as the manager.
if [[ ! -e third_party/zstd/.git ]]; then
    git -c url.https://github.com/.insteadOf=git@github.com: \
        submodule update --init --depth 1 third_party/zstd
fi
if [[ $(git -C third_party/zstd rev-parse HEAD) != "$(git rev-parse HEAD:third_party/zstd)" ]]; then
    echo "Unexpected Zstandard revision in third_party/zstd" >&2
    exit 1
fi
export NBT_SDK_DIR="$sdk"
if [[ $# -eq 1 && "$1" == --check-ecosystem ]]; then
    exec nice make -j "$jobs" -s -f tools/macos/preview.mk check-ecosystem
fi
if [[ $# -eq 1 && "$1" == --check-orbit ]]; then
    nice make -j "$jobs" -s -f tools/macos/core.mk check-core
    nice make -j "$jobs" -s -f tools/macos/preview.mk orbit-comparison
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
    build/orbit-native/orbit > "$out/manager"
    # Equal empty or identically truncated streams also compare equal.
    expected=$((32 * 4 * (720 * 270 + 1280 * 480 + 1440 * 540)))
    actual=$(wc -c < "$out/manager")
    if (( actual != expected )); then
        echo "Orbit expected $expected bytes, received $actual" >&2
        exit 1
    fi
    build/preview/orbit | cmp "$out/manager" -
    echo "Orbit: 96 frames match, all four bytes per pixel"
    exit 0
fi
if [[ $# -eq 1 && "$1" == --check-home ]]; then
    exec nice make -j "$jobs" -s -f tools/macos/preview.mk check-home
fi
nice make -j "$jobs" -s -f tools/macos/preview.mk preview
if [[ $# -eq 1 && "$1" == --watch ]]; then
    exec python3 tools/macos/watch.py "$jobs"
fi
exec build/preview/mrh-preview "$@"
