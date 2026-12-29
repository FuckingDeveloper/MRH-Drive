// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/telemetry.hpp"
#include "nbt/gui/hmi_hold.hpp"
#include <stdio.h>
#include <string.h>

namespace nbt {
namespace gui {
namespace {
const unsigned kExpiryMs = 2500;
bool fresh(uint64_t now, uint64_t then) {
    return then && now >= then && now - then <= kExpiryMs;
}

// Fixed number of canonical decimal fields with exactly one trailing newline.
// A partial overwrite or a longer record is ignored.
bool numbers(const char *line, int length, uint64_t *values, size_t count, char separator,
             char end) {
    int pos = 0;
    for (size_t i = 0; i < count; ++i) {
        int begin = pos;
        uint64_t n = 0;
        while (pos < length && line[pos] >= '0' && line[pos] <= '9') {
            unsigned digit = static_cast<unsigned>(line[pos++] - '0');
            if (n > (UINT64_MAX - digit) / 10) {
                return false;
            }
            n = n * 10 + digit;
        }
        if (pos == begin || (pos - begin > 1 && line[begin] == '0') || pos == length ||
            line[pos++] != (i + 1 == count ? end : separator)) {
            return false;
        }
        values[i] = n;
    }
    return pos == length;
}

bool fields(const char *file, uint64_t *values, size_t count) {
    char line[128];
    const int length = shmemReadLine(file, line, sizeof(line));
    return length > 0 && static_cast<size_t>(length) < sizeof(line) &&
           numbers(line, length, values, count, ' ', '\n');
}

bool activeLease(const char *request, uint64_t now, uint64_t *lease) {
    return fields(request, lease, 2) && lease[0] && lease[0] <= lease[1] && fresh(now, lease[1]);
}

// A single signed CDS decimal, in degrees C. Avoid locale-dependent floating point.
bool exterior(const char *json, int &celsius) {
    const char prefix[] = "{\"temperatureExterior\":";
    if (!json || strncmp(json, prefix, sizeof(prefix) - 1)) {
        return false;
    }
    const char *p = json + sizeof(prefix) - 1;
    const bool negative = *p == '-';
    if (negative) {
        ++p;
    }
    if (*p < '0' || *p > '9') {
        return false;
    }
    int whole = *p++ - '0';
    if (whole && *p >= '0' && *p <= '9') {
        whole = whole * 10 + *p++ - '0';
    }
    int tenth = 0;
    if (*p == '.') {
        ++p;
        if (*p < '0' || *p > '9') {
            return false;
        }
        tenth = *p++ - '0';
    }
    if (strcmp(p, "}") || whole * 10 + tenth > 800) {
        return false;
    }
    celsius = (negative ? -1 : 1) * (whole + (tenth >= 5 ? 1 : 0));
    return true;
}

Weather::Kind condition(uint64_t code, uint64_t day) {
    switch (code) {
    case 0:
    case 1:
        return day ? Weather::Clear : Weather::Moon;
    case 2:
    case 3:
        return Weather::Cloud;
    case 45:
    case 48:
        return Weather::Fog;
    case 51:
    case 53:
    case 55:
    case 56:
    case 57:
    case 61:
    case 63:
    case 65:
    case 66:
    case 67:
    case 80:
    case 81:
    case 82:
        return Weather::Rain;
    case 71:
    case 73:
    case 75:
    case 77:
    case 85:
    case 86:
        return Weather::Snow;
    case 95:
    case 96:
    case 99:
        return Weather::Storm;
    default:
        return Weather::NoWeather;
    }
}

bool validForecast(const uint64_t *v) {
    return v[1] <= 1 && condition(v[0], v[1]) != Weather::NoWeather && v[2] >= 10 && v[2] <= 180 &&
           v[3] <= 101;
}

bool send(const char *file, const char *line, int length, size_t capacity) {
    return length > 0 && static_cast<size_t>(length) < capacity &&
           !shmemWriteLine(file, line, static_cast<size_t>(length));
}
bool requestSamples(const char *path, uint64_t start, uint64_t now) {
    char text[48];
    int n = snprintf(text, sizeof(text), "%llu %llu\n", static_cast<unsigned long long>(start),
                     static_cast<unsigned long long>(now));
    return send(path, text, n, sizeof(text));
}
} // namespace

bool publishExterior(uint64_t now, const char *json, const char *request, const char *path) {
    uint64_t lease[2];
    int degree;
    if (!exterior(json, degree) || !activeLease(request, now, lease)) {
        return false;
    }
    char text[56];
    const int n =
        snprintf(text, sizeof(text), "%llu %llu %d\n", static_cast<unsigned long long>(lease[0]),
                 static_cast<unsigned long long>(now), degree + 100);
    return send(path, text, n, sizeof(text));
}

ForecastResult publishForecast(uint64_t now, const char *value, const char *path) {
    uint64_t v[4] = {};
    if (!now || !value || strlen(value) > 24) {
        return ForecastInvalid;
    }
    if (!strcmp(value, "off")) {
        now = 0;
    } else if (!numbers(value, static_cast<int>(strlen(value)) + 1, v, 4, ':', '\0') ||
               !validForecast(v)) {
        return ForecastInvalid;
    }
    char text[56];
    const int n =
        snprintf(text, sizeof(text), "%llu %u %u %u %u\n", static_cast<unsigned long long>(now),
                 static_cast<unsigned>(v[0]), static_cast<unsigned>(v[1]),
                 static_cast<unsigned>(v[2]), static_cast<unsigned>(v[3]));
    return send(path, text, n, sizeof(text)) ? ForecastSaved : ForecastUnavailable;
}

Weather OrbitReader::weather(uint64_t now, const char *outside, const char *forecast) {
    if (!start_ || now < start_) {
        return Weather();
    }
    if (weatherRead_ && now >= weatherRead_ && now - weatherRead_ < 1000) {
        return conditions_;
    }
    weatherRead_ = now;
    conditions_ = Weather();
    uint64_t v[5];
    if (fields(forecast, v, 5) && v[0] && now >= v[0] && now - v[0] < 30 * 60000 &&
        validForecast(v + 1)) {
        conditions_ = Weather{condition(v[1], v[2]), static_cast<int>(v[3]) - 100,
                              static_cast<unsigned>(v[4])};
    }
    if (fields(outside, v, 3) && v[0] == start_ && v[1] >= start_ && now >= v[1] &&
        now - v[1] < 30000 && v[2] >= 20 && v[2] <= 180) {
        if (conditions_.kind == Weather::NoWeather) {
            conditions_ = Weather{Weather::Outside, 0, 101};
        }
        conditions_.celsius = static_cast<int>(v[2]) - 100;
    }
    return conditions_;
}

const char *gearLabel(unsigned gear) {
    // CDS codes for the 8-speed automatic. No inference from engine RPM.
    static const char *const labels[] = {"--", "N",  "R",  "P",  "D1", "D2",
                                         "D3", "D4", "D5", "D6", "D7", "D8"};
    return gear < sizeof(labels) / sizeof(labels[0]) ? labels[gear] : labels[0];
}

Telemetry CarSample::display(uint64_t now) const {
    Telemetry result = {};
    if (fresh(now, speedMs) && speed <= 400) {
        result.hasSpeed = true;
        result.speed = speed;
    }
    if (fresh(now, gearMs) && gear <= 11) {
        result.gear = gear;
    }
    return result;
}

bool publishOrbit(uint64_t now, const CarSample &sample, const char *request, const char *reply) {
    uint64_t lease[2];
    if (!activeLease(request, now, lease)) {
        return false;
    }
    const auto value = sample.display(now);
    char text[96];
    const int n = snprintf(
        text, sizeof(text), "%llu %llu %u %llu %u\n", static_cast<unsigned long long>(lease[0]),
        static_cast<unsigned long long>(value.hasSpeed ? sample.speedMs : 0), value.speed,
        static_cast<unsigned long long>(value.gear ? sample.gearMs : 0), value.gear);
    return send(reply, text, n, sizeof(text));
}

Telemetry OrbitReader::poll(bool visible, uint64_t now, const char *request, const char *reply) {
    if (!visible || !now || now < requested_ || now < read_) {
        if (start_) {
            (void)requestSamples(request, 0, 0);
        }
        *this = OrbitReader();
        return Telemetry();
    }
    if (!start_) {
        start_ = now;
    }
    if (!requested_ || now - requested_ >= 1000) {
        requested_ = now;
        if (!requestSamples(request, start_, now)) {
            sample_ = CarSample();
            return Telemetry();
        }
    }
    if (!read_ || now - read_ >= 200) {
        read_ = now;
        uint64_t v[5];
        if (fields(reply, v, 5) && v[0] == start_ && v[1] <= now && v[3] <= now && v[2] <= 400 &&
            v[4] <= 11) {
            sample_ =
                CarSample{v[1], v[3], static_cast<unsigned>(v[2]), static_cast<unsigned>(v[4])};
        }
    }
    return sample_.display(now);
}
} // namespace gui
} // namespace nbt
