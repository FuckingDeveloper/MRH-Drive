// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/ui_view.hpp"

namespace preview {
// Synthetic fixtures only. All signals use the same monotonic clock as the UI.
// Raw speed, gear and their timestamps pass through the production expiry rules.
struct DemoDrive {
    enum Mode { Manual, Trip, Stop };
    Mode mode = Manual;
    unsigned speed = 86, gear = 8, rpm = 0, weather = 0;
    bool connected = true, braking = false;
    unsigned missing = 0;
    uint64_t start = UINT64_MAX;
    unsigned coastFrom = 0;
    nbt::gui::CarSample sample = {};

    static unsigned automatic(unsigned kmh) {
        const unsigned shifts[] = {16, 29, 46, 65, 87, 105, 121};
        unsigned n = 0;
        for (auto threshold : shifts) {
            n += kmh >= threshold;
        }
        return n + 4;
    }

    // One 26 s lap: P, accelerate to 84 km/h, cruise, stop, reverse and park.
    void trip(unsigned ms) {
        braking = false;
        if (ms < 1500 || ms >= 24500) {
            speed = 0;
            gear = 3;
        } else if (ms < 21000) {
            braking = ms >= 14000;
            speed = ms < 11500   ? (ms - 1500) * 84 / 10000
                    : ms < 14000 ? 84
                    : ms < 20000 ? (20000 - ms) * 84 / 6000
                                 : 0;
            gear = automatic(speed);
        } else {
            braking = ms >= 23500;
            speed = ms < 22000 ? (ms - 21000) * 6 / 1000 : braking ? (24500 - ms) * 6 / 1000 : 6;
            gear = 2;
        }
    }

    nbt::gui::Telemetry at(uint64_t now) {
        if (now < start) {
            start = now;
        }
        const uint64_t elapsed = now - start;
        if (mode == Trip) {
            trip(static_cast<unsigned>(elapsed % 26000));
        } else if (mode == Stop) {
            const uint64_t loss = elapsed / 65;
            speed = loss >= coastFrom ? 0u : coastFrom - static_cast<unsigned>(loss);
            if (gear >= 4) {
                gear = automatic(speed);
            }
        }
        // Illustrative ratio curve for the monitor, not a BMW gearbox model.
        const unsigned ratios[] = {0, 0, 85, 0, 145, 90, 62, 45, 34, 28, 23, 18};
        const unsigned revs = gear < 12 ? speed * ratios[gear] : 0;
        rpm = revs < 750 ? 750 : revs > 7000 ? 7000 : revs;
        if (!connected) {
            sample = {};
        } else {
            if (missing != 1) {
                sample.speedMs = now;
                sample.speed = speed;
            }
            if (missing != 2) {
                sample.gearMs = now;
                sample.gear = gear;
            }
        }
        auto reading = sample.display(now);
        reading.simulated = true;
        return reading;
    }
    void apply(nbt::gui::UiView &view, uint64_t now) {
        view.telemetry = at(now);
        view.brakeLight = connected && braking;
        const int temps[] = {0, 21, 7, -6};
        view.weather.kind = static_cast<nbt::gui::Weather::Kind>(weather);
        view.weather.celsius = temps[weather];
        const unsigned chances[] = {0, 0, 80, 65};
        view.weather.probability = chances[weather];
    }
    bool key(unsigned input, bool down, bool repeated) {
        if (input == 'x' || input == 'j' || input == 'w') {
            if (down && !repeated) {
                if (input == 'w') {
                    weather = (weather + 1) % 4;
                } else if (input == 'x') {
                    connected = !connected;
                    missing = 0;
                } else {
                    connected = true;
                    missing = (missing + 1) % 3;
                }
            }
            return true;
        }
        const bool adjust = input == '+' || input == '=' || input == '-';
        if (!adjust && input != 'v' && input != 'k' && input != 'r' && input != 'p' &&
            input != 'g') {
            return false;
        }
        if (!down || (repeated && !adjust)) {
            return true;
        }
        const Mode old = mode;
        start = UINT64_MAX;
        mode = Manual;
        braking = false;
        if (input == 'v') {
            if (old != Trip) {
                mode = Trip;
            }
        } else if (input == 'k') {
            if (old != Stop) {
                mode = Stop;
                coastFrom = speed;
                braking = true;
            }
        } else if (input == 'p' || input == 'r') {
            gear = input == 'p' ? 3 : 2;
            speed = gear == 3 ? 0 : 5;
        } else if (input == 'g') {
            const unsigned presets[] = {0, 0, 5, 0, 12, 25, 42, 63, 86, 98, 110, 120};
            gear = gear == 11 ? 3 : gear == 3 ? 2 : gear == 2 ? 1 : gear == 1 ? 4 : gear + 1;
            speed = presets[gear];
        } else {
            if (input == '-') {
                speed = speed < 5 ? 0 : speed - 5;
            } else if (speed <= 295) {
                speed += 5;
            }
            if (speed && gear < 4) {
                gear = 4;
            }
        }
        return true;
    }
};
} // namespace preview
