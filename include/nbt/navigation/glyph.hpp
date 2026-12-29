// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <stdint.h>
namespace nbt {
namespace navigation {
// Terminal coordinates, 160 x 96. Each entry is x1, y1, x2, y2, colour, rectangle.
struct Glyph {
    uint8_t parts[7][6];
    unsigned count;
};
Glyph glyph(uint8_t detail);
} // namespace navigation
} // namespace nbt
