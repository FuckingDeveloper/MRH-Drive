// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <stdint.h>

namespace nbt {
namespace gui {
// Display only. Never used for a vehicle, phone, diagnostic or parking decision.
struct Telemetry {
    unsigned speed, gear; // km/h and CDS gear code; zero gear is unknown
    bool hasSpeed, simulated;
    bool operator==(const Telemetry &other) const {
        return speed == other.speed && gear == other.gear && hasSpeed == other.hasSpeed &&
               simulated == other.simulated;
    }
};

struct CarSample {
    uint64_t speedMs, gearMs;
    unsigned speed, gear;
    Telemetry display(uint64_t now) const;
};
const char *gearLabel(unsigned gear);

static const char kOrbitRequest[] = "/dev/shmem/nbt-manager-orbit-request";
static const char kOrbitSample[] = "/dev/shmem/nbt-manager-orbit-sample";
// The plugin answers only a fresh GUI request. Both processes use CLOCK_MONOTONIC.
bool publishOrbit(uint64_t now, const CarSample &sample, const char *request = kOrbitRequest,
                  const char *reply = kOrbitSample);

class OrbitReader {
public:
    OrbitReader() : start_(0), requested_(0), read_(0), sample_() {
    }
    Telemetry poll(bool visible, uint64_t now, const char *request = kOrbitRequest,
                   const char *reply = kOrbitSample);

private:
    uint64_t start_, requested_, read_;
    CarSample sample_;
};
} // namespace gui
} // namespace nbt
