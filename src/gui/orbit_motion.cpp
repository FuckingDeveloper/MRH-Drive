// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/orbit.hpp"
#include "nbt/ui/motion.hpp"

namespace nbt {
namespace gui {
namespace {
// One timeline for the active page, advanced by prepare(), never by repaint.
struct Timeline {
    uint64_t last;
    uint32_t travel;
    bool active;
};
} // namespace
void animateDrive(UiView &view, uint64_t now) {
    static Timeline clock;
    view.orbitPhase = 0;
    if (!view.orbit || !view.appGrid || !view.appTiles || view.modal.shown || view.installCard ||
        !ui::motion()) {
        clock = Timeline();
        return;
    }
    if (!clock.active || now < clock.last) {
        clock = Timeline();
        clock.active = true;
        clock.last = now;
    }
    const auto &car = view.telemetry;
    const uint64_t dt = now - clock.last;
    if (!car.hasSpeed || !car.speed || car.speed > 400) {
        clock.last = now;
    } else if (dt >= 32) {
        // km/h * milliseconds / 3600 = metres. Never replay a long stall.
        uint32_t delta = static_cast<uint32_t>(dt > 120 ? 120 : dt) * car.speed * 4096 / 3600;
        clock.travel += car.gear == 2 ? 0u - delta : delta;
        clock.last = now;
    }
    view.orbitPhase = clock.travel;
}
} // namespace gui
} // namespace nbt
