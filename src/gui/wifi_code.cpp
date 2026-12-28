// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/wifi_code.hpp"

#include "nbt/core/secure.hpp"

#include <errno.h>
#include <stdint.h>
#include <string.h>

namespace nbt {
namespace gui {
namespace {

bool printable(const char *text, size_t min, size_t max) {
    const size_t length = text ? strlen(text) : 0;
    if (length < min || length > max) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        if (text[i] < 0x20 || text[i] > 0x7e) {
            return false;
        }
    }
    return true;
}

bool append(core::Span<char> out, size_t &used, const char *text, bool escape) {
    for (; *text; ++text) {
        const bool special = escape && strchr("\\;,:\"", *text);
        if (used + (special ? 2u : 1u) >= out.size()) {
            return false;
        }
        if (special) {
            out.data()[used++] = '\\';
        }
        out.data()[used++] = *text;
    }
    out.data()[used] = 0;
    return true;
}

} // namespace

bool wifiSsidValid(const char *ssid) {
    const size_t length = ssid ? strlen(ssid) : 0;
    if (length < 1 || length > kWifiSsidMax) {
        return false;
    }
    for (size_t i = 0; i < length;) {
        const unsigned char lead = static_cast<unsigned char>(ssid[i]);
        if (lead < 0x80) {
            if (lead < 0x20 || lead == 0x7f) {
                return false;
            }
            ++i;
            continue;
        }
        // One character of two to four bytes: no stray or missing continuation
        // byte, no longer form of a shorter one, no surrogate, no C1 control.
        const size_t bytes = lead >= 0xf0 ? 4u : lead >= 0xe0 ? 3u : 2u;
        if (lead < 0xc2 || lead > 0xf4 || length - i < bytes) {
            return false;
        }
        uint32_t point = lead & (0x7fu >> bytes);
        for (size_t k = 1; k < bytes; ++k) {
            const unsigned char next = static_cast<unsigned char>(ssid[i + k]);
            if ((next & 0xc0) != 0x80) {
                return false;
            }
            point = (point << 6) | (next & 0x3fu);
        }
        if (point < (bytes == 2   ? 0xa0u
                     : bytes == 3 ? 0x800u
                                  : 0x10000u) ||
            point > 0x10ffff || (point >= 0xd800 && point <= 0xdfff)) {
            return false;
        }
        i += bytes;
    }
    return true;
}

bool wifiPassValid(const char *pass) {
    return printable(pass, 8, kWifiPassMax);
}

core::Status wifiCodeText(const char *ssid, const char *pass, core::Span<char> out) {
    size_t used = 0;
    if (!out.data() || !out.size() || !wifiSsidValid(ssid) || !wifiPassValid(pass)) {
        return core::Status::error(EINVAL, "no Wi-Fi to join");
    }
    if (append(out, used, "WIFI:T:WPA;S:", false) && append(out, used, ssid, true) &&
        append(out, used, ";P:", false) && append(out, used, pass, true) &&
        append(out, used, ";;", false)) {
        return core::Status();
    }
    core::secureClear(out.data(), out.size());
    return core::Status::error(ERANGE, "Wi-Fi code too long");
}

} // namespace gui
} // namespace nbt
