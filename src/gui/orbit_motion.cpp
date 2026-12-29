// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/orbit.hpp"
#include "nbt/ui/motion.hpp"

namespace nbt {
namespace gui {
namespace {
// One timeline for the active page, advanced by prepare(), never by repaint.
struct Timeline {
    uint64_t last, started;
    unsigned target;
    size_t focus;
    uint32_t travel;
    UiView::Planet from, current;
    bool active, turning;

    void turn(unsigned tone, size_t selected, uint64_t now) {
        if (tone != target || selected != focus) {
            focus = selected;
            from = current;
            if (!turning) {
                from.mix[target] = 255;
            }
            target = tone;
            started = now;
            turning = true;
        }
        if (!turning) {
            return;
        }
        const uint64_t elapsed = now - started;
        current = UiView::Planet();
        if (elapsed >= 480) {
            turning = false;
            return;
        }
        // Keep the actual colour on an interrupted turn, even on fast knob repeats.
        unsigned t = static_cast<unsigned>(elapsed) * 256 / 480;
        unsigned blend = t * t * (768 - 2 * t) / 65536;
        unsigned remainder = 255;
        for (unsigned i = 0; i < 6; ++i) {
            if (i != target) {
                current.mix[i] = static_cast<unsigned char>(from.mix[i] * (256 - blend) / 256);
                remainder -= current.mix[i];
            }
        }
        current.mix[target] = static_cast<unsigned char>(remainder);
        current.arc = static_cast<unsigned char>(1 + blend * 253 / 256);
    }
};
} // namespace
void animateDrive(UiView &view, uint64_t now) {
    static Timeline clock;
    view.planet = UiView::Planet();
    view.orbitPhase = 0;
    if (!view.orbit || !view.appGrid || !view.appTiles || view.modal.shown || view.installCard ||
        !ui::motion()) {
        clock = Timeline();
        return;
    }
    const unsigned tone = orbitTone(view);
    if (!clock.active || now < clock.last) {
        clock = Timeline();
        clock.active = true;
        clock.last = now;
        clock.target = tone;
        clock.focus = view.focus;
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
    clock.turn(tone, view.focus, now);
    view.planet = clock.current;
    view.orbitPhase = clock.travel;
}
} // namespace gui
} // namespace nbt
