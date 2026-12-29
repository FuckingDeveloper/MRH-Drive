// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/orbit.hpp"
#include "nbt/ui/motion.hpp"
#include <string.h>

namespace nbt {
namespace gui {
namespace {
// Eased transitions are sampled by time, independently of paint frequency.
// Reversing an unfinished fade starts at its current opacity.
struct Blend {
    uint64_t start;
    unsigned from, to, duration;
    unsigned at(uint64_t now) const {
        if (!duration || now < start || now - start >= duration) {
            return to;
        }
        const unsigned p = static_cast<unsigned>(now - start) * 256 / duration;
        const unsigned eased = p * p * (768 - 2 * p) / 65536;
        return (from * (256 - eased) + to * eased + 128) / 256;
    }
    void aim(uint64_t now, unsigned target, unsigned ms) {
        const auto initial = at(now);
        start = now;
        from = initial;
        to = target;
        duration = ms;
    }
};

// One timeline for the active page, advanced by prepare(), never by repaint.
struct Timeline {
    uint64_t last;
    uint32_t travel;
    bool active, home;
    Screen screen;
    size_t focus;
    char title[kTextMax + 1];
    Blend veil, press;
    void controls(UiView &v, uint64_t now, bool initial) {
        const bool changed = home != v.appGrid || screen != v.screen ||
                             (v.screen == Settings && strcmp(title, v.title));
        const unsigned target = v.orbitIdle ? 255u : 0u;
        const bool snap = initial || v.night.value[NightOptions::Transitions] || v.modal.shown;
        if (snap) {
            veil = Blend{now, target, target, 0};
        } else if (changed) {
            veil = Blend{now, 186, target, 210};
        } else if (veil.to != target) {
            veil.aim(now, target, v.orbitIdle ? 360u : 180u);
        }
        const unsigned shade = veil.at(now);
        if (shade != target) {
            v.orbitFade = static_cast<unsigned char>(shade ? shade : 1);
        }
        if (snap || changed || !v.appGrid || v.orbitIdle || v.focus >= v.appTiles) {
            press = Blend();
        } else {
            const unsigned down = v.orbitPressed || v.busy ? 255u : 0u;
            if (v.focus != focus) {
                press = Blend{now, 180, down, 155};
            } else if (press.to != down) {
                press.aim(now, down, down ? 85u : 140u);
            }
            v.orbitPress = static_cast<unsigned char>(press.at(now));
        }
        home = v.appGrid;
        screen = v.screen;
        focus = v.focus;
        memcpy(title, v.title, sizeof(title));
    }
};
} // namespace
void animateDrive(UiView &view, uint64_t now) {
    static Timeline clock;
    view.orbitPhase = 0;
    view.orbitPress = view.orbitFade = 0;
    if (!view.showsOrbitRoad() || !ui::motion()) {
        clock = Timeline();
        return;
    }
    const bool initial = !clock.active || now < clock.last;
    if (initial) {
        clock = Timeline();
        clock.active = true;
        clock.last = now;
    }
    clock.controls(view, now, initial);
    const auto &car = view.telemetry;
    const uint64_t dt = now - clock.last;
    if (view.night.value[NightOptions::Road] || view.modal.shown || !car.hasSpeed || !car.speed ||
        car.speed > 400) {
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
