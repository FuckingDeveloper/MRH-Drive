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

// Only display data. Outside is temperature without a forecast.
struct Weather {
    enum Kind { NoWeather, Clear, Rain, Snow, Cloud, Fog, Storm, Moon, Outside } kind;
    int celsius;
    unsigned probability; // precipitation in the next hourly interval, 101 when unavailable
    bool operator==(const Weather &other) const {
        return kind == other.kind && celsius == other.celsius && probability == other.probability;
    }
};
static const char kOutside[] = "/dev/shmem/nbt-manager-orbit-outside";
static const char kForecastName[] = "nbt-manager-orbit-weather";
static const char kForecast[] = "/dev/shmem/nbt-manager-orbit-weather";
bool publishExterior(uint64_t now, const char *json, const char *request = kOrbitRequest,
                     const char *path = kOutside);
enum ForecastResult { ForecastSaved, ForecastInvalid, ForecastUnavailable };
ForecastResult publishForecast(uint64_t now, const char *value, const char *path = kForecast);

class OrbitReader {
public:
    OrbitReader() : start_(0), requested_(0), read_(0), sample_(), weatherRead_(0), conditions_() {
    }
    Telemetry poll(bool visible, uint64_t now, const char *request = kOrbitRequest,
                   const char *reply = kOrbitSample);

    Weather weather(uint64_t now, const char *outside = kOutside, const char *forecast = kForecast);

private:
    uint64_t start_, requested_, read_;
    CarSample sample_;
    uint64_t weatherRead_;
    Weather conditions_;
};
} // namespace gui
} // namespace nbt
