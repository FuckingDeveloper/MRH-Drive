// SPDX-License-Identifier: MPL-2.0
#include "navigation_demo.hpp"
namespace preview {
using namespace nbt::navigation;
namespace {
struct Step {
    int iap;
    Turn bridge;
    unsigned metres;
    const char *road;
};
const Step steps[] = {{2, Right, 350, "Тверская ул."},        {1, Left, 220, "Садовое кольцо"},
                      {51, Straight, 1200, "Ленинский пр-т"}, {4, UTurnLeft, 150, "Площадь Мира"},
                      {23, ExitRight, 460, "Съезд 12"},       {10, Destination, 80, "Финиш"}};
constexpr unsigned count = sizeof(steps) / sizeof(steps[0]);
} // namespace
bool NavigationDemo::key(unsigned k, bool down, bool repeat) {
    if (!k || k > 127 || !strchr("[]cflyzi", static_cast<int>(k))) {
        return false;
    }
    if (!down || repeat) {
        return true;
    }
    changed = true;
    switch (k) {
    case 'c':
        android = !android;
        factory = false;
        break;
    case 'f':
        factory = !factory;
        break;
    case 'l':
        loss = !loss;
        break;
    case 'y':
        playing = !playing;
        break;
    case 'z':
        cancel = !cancel;
        recalculating = loss = false;
        break;
    case 'i':
        recalculating = !recalculating;
        cancel = loss = false;
        break;
    default:
        step = (step + (k == ']' ? 1 : count - 1)) % count;
        travelled = 0;
        cancel = recalculating = loss = false;
    }
    return true;
}
void NavigationDemo::tick(uint64_t now, unsigned speed) {
    const uint64_t dt = previous && now > previous ? now - previous : 0;
    previous = now;
    // Freeze the virtual source clock when stepping manually.
    if (!changed && !playing) {
        return;
    }
    clock += changed ? 1 : dt;
    if (!changed && !cancel && !recalculating && !loss) {
        travelled += speed * static_cast<double>(dt) / 3600.0;
        if (travelled >= steps[step].metres) {
            step = (step + 1) % count;
            travelled = 0;
        }
    }
    changed = false;
    const Step &s = steps[step];
    const unsigned metres = s.metres - static_cast<unsigned>(travelled);
    Maneuver m = {};
    m.connected = !android && !loss;
    m.valid = m.connected && !cancel;
    m.route = recalculating ? 5 : 1;
    m.type = s.iap;
    m.index = step;
    m.metres = metres;
    m.distanceText = true;
    memcpy(m.road, s.road, strlen(s.road) + 1);
    // Standstill is an explicit new simulated measurement. Real CPA only publishes changes.
    if (!speed && playing && !cancel && !recalculating && !loss) {
        m.index += static_cast<unsigned>(clock / 500) * count;
    }
    if (loss) {
        guidance.unavailable();
    } else {
        guidance.receive(publisher.update(m, clock), clock);
    }
    auto bridge = nbt_hud_make(NBT_HUD_CLEAR, clock);
    if (android && !loss && !cancel && !recalculating) {
        bridge = nbt_hud_make(NBT_HUD_TURN, clock, metres, s.bridge);
        memcpy(bridge.label, m.road, sizeof(bridge.label));
    }
    result = guidance.select(bridge, !factory, clock);
    if (android && recalculating && result.state == State::Idle) {
        // The Bridge sends CLEAR while recalculating, with no separate reason code.
        result.state = State::Rerouting;
    }
}
} // namespace preview
