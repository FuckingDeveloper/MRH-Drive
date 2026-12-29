// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/reply_parser.hpp"
#include "nbt/util.h"
#include <string.h>

namespace nbt {
namespace gui {
namespace {

int parseNames(const char *reply, const char *tag, char *copy, char **f, uint64_t *count,
               size_t limit) {
    char number[3];
    const size_t tagLength = strlen(tag);
    if (strncmp(reply, tag, tagLength) || reply[tagLength] != '\t') {
        return -1;
    }
    const char *tab = reply + tagLength;
    size_t i = 0;
    for (; tab[1 + i] && tab[1 + i] != '\t'; ++i) {
        if (i + 1 >= sizeof(number)) {
            return -1;
        }
        number[i] = tab[1 + i];
    }
    number[i] = 0;
    return nbt_parse_u64(number, count, 0) || *count > limit ||
                   ReplyParser::split(copy, reply, f, static_cast<size_t>(*count) + 2)
               ? -1
               : 0;
}

// "<application>" or "<application>|<value>": the value ("" without), NULL if malformed.
const char *entry(char *field, size_t valueMax) {
    char *value = strchr(field, '|');
    if (value) {
        *value++ = 0;
    }
    const bool ok = !value || (*value && strlen(value) <= valueMax);
    return ok && nbt_token_valid(field, kIdMax, 0) ? (value ? value : "") : NULL;
}

} // namespace

int ReplyParser::parseApps(UiController &ui, const char *reply) {
    char copy[kReplyMax], *f[kAppReplyFields];
    uint64_t count = 0;
    if (parseNames(reply, "APPS", copy, f, &count, kAppsMax)) {
        return -1;
    }
    ui.appCount = 0; // a malformed list is a protocol error: the GUI stops
    for (size_t i = 0; i < count; ++i) {
        const char *value = entry(f[i + 2], 6); // "update": disabled until updated
        if (!value || nbt_app_bundled(f[i + 2]) || (value[0] && strcmp(value, "update")) ||
            ui.appIndex(f[i + 2]) != ui.appCount) { // or listed twice
            return -1;
        }
        ui.needsUpdate[i] = value[0] != 0;
        strcpy(ui.apps[ui.appCount++], f[i + 2]);
    }
    memset(ui.running, 0, sizeof(ui.running));
    memset(ui.service, 0, sizeof(ui.service));
    memset(ui.appStatus, 0, sizeof(ui.appStatus));
    return 0;
}

// RUNNING ("<app>|<status>" or "<app>") or SERVICES (`status` NULL): each app once.
static int parseAppSet(UiController &ui, const char *reply, const char *head, unsigned char *flags,
                       char (*status)[kAppStatusMax + 1]) {
    char copy[kReplyMax], *f[kAppReplyFields];
    unsigned char set[kAppsMax] = {};
    char text[kAppsMax][kAppStatusMax + 1] = {};
    uint64_t count = 0;
    bool other = false;
    size_t ordinary = 0;
    const size_t limit = kAppsMax + (status ? NBT_BUNDLED_COUNT : 0);
    if (parseNames(reply, head, copy, f, &count, limit)) {
        return -1;
    }
    bool target = false; // RUNNING also lists the self test's applications, never listed
    for (size_t i = 0; i < count; ++i) {
        const char *value = entry(f[i + 2], status ? kAppStatusMax : 0);
        const bool bundled = nbt_app_bundled(f[i + 2]);
        if (bundled) {
            size_t k = 0;
            while (k < NBT_BUNDLED_COUNT && strcmp(f[i + 2], nbt_bundled_apps[k].app)) {
                ++k;
            }
            if (!status || k == NBT_BUNDLED_COUNT) {
                return -1;
            }
        } else if (++ordinary > kAppsMax) {
            return -1;
        }
        target = target || (value && !strcmp(f[i + 2], ui.target));
        const size_t j = value ? ui.appIndex(f[i + 2]) : ui.appCount;
        if (j == ui.appCount && value) {
            // A phone can install an app between LIST and RUNNING. Do not lose the
            // current selection. Request a fresh list unless this is a self-test.
            for (size_t prior = 0; prior < i; ++prior) {
                if (!strcmp(f[prior + 2], f[i + 2])) {
                    return -1;
                }
            }
            other = other || !bundled;
            continue;
        }
        if (j == ui.appCount || set[j]) {
            return -1;
        }
        set[j] = 1;
        strcpy(text[j], value);
    }
    memcpy(flags, set, sizeof(set));
    if (status) { // RUNNING
        memcpy(status, text, sizeof(text));
        ui.targetRunning = target;
        ui.listStale = other;
    }
    return 0;
}
int ReplyParser::parseRunning(UiController &ui, const char *reply) {
    return parseAppSet(ui, reply, "RUNNING", ui.running, ui.appStatus);
}
int ReplyParser::parseServices(UiController &ui, const char *reply) {
    return parseAppSet(ui, reply, "SERVICES", ui.service, NULL);
}

} // namespace gui
} // namespace nbt
