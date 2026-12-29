// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/navigation/guidance.hpp"
namespace preview {
class NavigationDemo {
    nbt::navigation::Publisher publisher;
    nbt::navigation::Guidance guidance;
    uint64_t previous = 0, clock = 10000;
    unsigned step = 0;
    double travelled = 0;
    bool changed = true;

public:
    nbt::navigation::Result result = {};
    bool android = false, factory = false, playing = true, loss = false, cancel = false,
         recalculating = false;
    bool key(unsigned input, bool down, bool repeat);
    void tick(uint64_t now, unsigned speed);
};
} // namespace preview
