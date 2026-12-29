// SPDX-License-Identifier: MPL-2.0
#include "nbt/navigation/glyph.hpp"
#include "nbt/navigation/guidance.hpp"
namespace nbt {
namespace navigation {
Glyph glyph(uint8_t d) {
    if (d == Destination) {
        return Glyph{{{80, 16, 115, 40, 1, 1}, {80, 16, 80, 74, 1, 0}}, 2};
    }
    if (d == UTurnLeft || d == UTurnRight) {
        Glyph result = {{{110, 86, 110, 30, 1, 0},
                         {110, 30, 95, 14, 1, 0},
                         {95, 14, 65, 14, 1, 0},
                         {65, 14, 50, 30, 1, 0},
                         {50, 30, 50, 70, 1, 0},
                         {50, 70, 34, 52, 1, 0},
                         {50, 70, 66, 52, 1, 0}},
                        7};
        if (d == UTurnRight) {
            for (auto &part : result.parts) {
                part[0] = static_cast<uint8_t>(160 - part[0]);
                part[2] = static_cast<uint8_t>(160 - part[2]);
            }
        }
        return result;
    }
    if (d == 1 || d == Straight) {
        return Glyph{{{80, 85, 80, 20, 1, 0}, {80, 20, 60, 38, 1, 0}, {80, 20, 100, 38, 1, 0}}, 3};
    }
    if (d == ExitLeft || d == ExitRight) {
        const uint8_t x = d == ExitLeft ? 32 : 128, back = d == ExitLeft ? 57 : 103;
        return Glyph{{{80, 85, 80, 61, 1, 0},
                      {80, 61, x, 13, 1, 0},
                      {x, 13, back, 13, 1, 0},
                      {x, 13, x, 38, 1, 0}},
                     4};
    }
    if ((d >= KeepLeft && d <= SharpRight) || (d >= ForkLeft && d <= 28)) {
        const uint8_t x = d % 2 ? 25 : 135, back = x < 80 ? 45 : 115;
        return Glyph{{{80, 85, 80, 40, 1, 0},
                      {80, 40, x, 40, 1, 0},
                      {x, 40, back, 25, 1, 0},
                      {x, 40, back, 55, 1, 0}},
                     4};
    }
    return Glyph();
}
} // namespace navigation
} // namespace nbt
