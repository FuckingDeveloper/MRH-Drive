// SPDX-License-Identifier: MPL-2.0
#pragma once

namespace nbt {
namespace gui {
// All inner menus show a translated crop at the same scale as the home camera.
// Multiples of nine also land on whole pixels at 1280 x 480.
enum { ListPan = 171, ListDrop = 27, ListRoadLeft = 16, ListRoadEnd = 276 };

// Shared 720 x 270 geometry for the offline glass and the live touch targets.
struct OrbitDock {
    explicit OrbitDock(int recent) : count(3 + recent) {
    }
    int width() const {
        return 70 + (count - 1) * 56 + (count > 3 ? 10 : 0);
    }
    int left() const {
        return 367 - width() / 2;
    }
    int center(int slot) const {
        return left() + 35 + slot * 56 + (slot >= 3 ? 10 : 0);
    }
    int count;
};
} // namespace gui
} // namespace nbt
