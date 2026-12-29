// SPDX-License-Identifier: MPL-2.0
#import "cluster.hpp"
#include "nbt/navigation/glyph.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

using namespace nbt::navigation;

// Compare the navigation area with the same dials at 0 km/h. The single speed
// digit and the 80 m distance both start to the right of this sample region.
static bool checkArrow(NSBitmapImageRep *idle, NSBitmapImageRep *frame, CGFloat scale, unsigned turn) {
    assert(frame && idle);
    unsigned changed = 0, white = 0, outside = 0;
    for (int y = 380 * scale; y < 510 * scale; ++y) {
        const auto *a = idle.bitmapData + y * idle.bytesPerRow;
        const auto *b = frame.bitmapData + y * frame.bytesPerRow;
        for (int x = 660 * scale; x < 794 * scale; ++x) {
            const auto *p = b + 4 * x;
            if (!memcmp(a + 4 * x, p, 4)) continue;
            ++changed;
            // Keep at least 3 reference pixels inside the 72 x 56 LCD slot.
            if (x < 723 * scale || x >= 789 * scale || y < 445 * scale || y >= 495 * scale)
                ++outside;
            if (p[0] > 220 && p[1] > 220 && p[2] > 220) ++white;
        }
    }
    if (!changed || outside || white * 2 < changed) {
        fprintf(stderr, "F82 turn %u at %g: %u changed pixels, %u white, %u outside\n",
                turn, scale, changed, white, outside);
        return false;
    }
    return true;
}

int main() {
    @autoreleasepool {
        auto s = std::make_shared<preview::Session>();
        s->instruments.hasSpeed = true;
        unsigned checked = 0, failures = 0;
        for (CGFloat scale : {.5, 1., 2.}) {
            s->navigation.result = {};
            auto idle = preview::clusterBitmap(*s, scale);
            for (unsigned turn = 1; turn <= 46; ++turn) {
                @autoreleasepool {
                    if (!glyph(turn).count) continue;
                    auto f = nbt_hud_make(NBT_HUD_TURN, 1000, 80, turn);
                    s->navigation.result = Guidance().select(f, true, 1000);
                    if (!checkArrow(idle, preview::clusterBitmap(*s, scale), scale, turn)) ++failures;
                    ++checked;
                }
            }
        }
        if (failures || checked != 19 * 3) return 1;
        printf("F82: %u white maneuver and LCD bounds checks passed\n", checked);
    }
}
