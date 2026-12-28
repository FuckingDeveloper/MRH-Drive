// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/telemetry.hpp"

namespace preview {
// Only in the simulator. No vehicle file or transport is opened here.
struct DemoDrive {
    unsigned speed = 86, gear = 8;
    bool connected = true;
    nbt::gui::Telemetry at(uint64_t now) const {
        const uint64_t stamp = connected ? now : 0;
        auto reading = nbt::gui::CarSample{stamp, stamp, speed, gear}.display(now);
        reading.simulated = true;
        return reading;
    }
    bool key(unsigned input, bool down, bool repeated) {
        if (input == 'x') {
            if (down && !repeated) {
                connected = !connected;
            }
        } else if (input == 'g') {
            if (down && !repeated) {
                const unsigned presets[] = {0, 0, 5, 0, 12, 25, 42, 63, 86, 98, 110, 120};
                gear = gear == 11 ? 3 : gear == 3 ? 2 : gear == 2 ? 1 : gear == 1 ? 4 : gear + 1;
                speed = presets[gear];
            }
        } else if (input == '+' || input == '=' || input == '-') {
            if (down) {
                if (input == '-') {
                    speed = speed < 5 ? 0 : speed - 5;
                } else if (speed <= 295) {
                    speed += 5;
                }
                if (speed && gear < 4) {
                    gear = 4;
                }
            }
        } else {
            return false;
        }
        return true;
    }
};
} // namespace preview
