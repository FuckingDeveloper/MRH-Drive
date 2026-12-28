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
export NBT_SDK_DIR="$sdk"
if [[ $# -eq 1 && "$1" == --check-home ]]; then
    exec nice make -j "$jobs" -s -f tools/macos/preview.mk check-home
fi
nice make -j "$jobs" -s -f tools/macos/preview.mk preview
if [[ $# -eq 1 && "$1" == --watch ]]; then
    exec python3 tools/macos/watch.py "$jobs"
fi
exec build/preview/mrh-preview "$@"
