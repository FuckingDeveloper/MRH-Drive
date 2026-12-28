// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/telemetry.hpp"
#include "nbt/gui/hmi_hold.hpp"
#include <stdio.h>

namespace nbt {
namespace gui {
namespace {
const unsigned kExpiryMs = 2500;
bool fresh(uint64_t now, uint64_t then) {
    return then && now >= then && now - then <= kExpiryMs;
}

// Fixed number of canonical decimal fields with exactly one trailing newline.
// A partial overwrite or a longer record is ignored.
bool fields(const char *file, uint64_t *values, size_t count) {
    char line[128];
    int length = shmemReadLine(file, line, sizeof(line));
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(line)) {
        return false;
    }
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
            line[pos++] != (i + 1 == count ? '\n' : ' ')) {
            return false;
        }
        values[i] = n;
    }
    return pos == length;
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
    if (!fields(request, lease, 2) || !lease[0] || lease[0] > lease[1] || !fresh(now, lease[1])) {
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
