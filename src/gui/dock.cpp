// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/dock.hpp"
#include "nbt/gui/theme.hpp"
#include "nbt/gui/ui_controller.hpp"
#include "nbt/log.h"
#include "nbt/storage/durable_text.hpp"
#include "nbt/util.h"
#include <errno.h>
#include <string.h>
#include <unistd.h>
namespace nbt {
namespace gui {
namespace {
const size_t limit = 3 + (3 + kAppsMax) * (kIdMax + 2);
}
size_t Dock::find(const Id *list, size_t n, const char *id) {
    for (size_t i = 0; i < n; ++i) {
        if (!strcmp(list[i], id)) {
            return i;
        }
    }
    return n;
}
void Dock::remove(Id *list, size_t n, size_t i) {
    if (i + 1 < n) {
        memmove(list + i, list + i + 1, (n - i - 1) * sizeof(Id));
    }
    list[n - 1][0] = 0;
}
void Dock::start(const char *root) {
    data = Data();
    // Never replace an unreadable or unknown profile with the fallback pins.
    mode = root ? Mode::ReadOnly : Mode::Memory;
    if (!root || !root_.initialize(root).ok()) {
        return;
    }
    auto f = root_.open(NBT_FS_MANAGER_DOCK, "manager", NULL, NBT_FS_READ);
    if (!f.get()) {
        if (f.status().code() == ENOENT) {
            mode = Mode::Writable;
        }
        return;
    }
    char record[limit + 1];
    size_t used = 0;
    while (used < sizeof(record)) {
        ssize_t n = read(f.value().get(), record + used, sizeof(record) - used);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0) {
            return;
        }
        if (!n) {
            break;
        }
        used += static_cast<size_t>(n);
    }
    if (used < 3 || used > limit || memcmp(record, "v1\n", 3) || memchr(record, 0, used)) {
        return;
    }
    record[used] = 0;
    Data next;
    size_t pins = 0, recent = 0;
    for (char *p = record + 3; *p;) {
        char *end = strchr(p, '\n');
        if (!end || (*p != '+' && *p != '-')) {
            return;
        }
        *end = 0;
        bool pin = *p == '+';
        Id *list = pin ? next.pins : next.recent;
        size_t &count = pin ? pins : recent;
        if (count >= (pin ? 3u : kAppsMax) || !nbt_token_valid(p + 1, kIdMax, 0) ||
            find(list, count, p + 1) != count) {
            return;
        }
        strcpy(list[count++], p + 1);
        p = end + 1;
    }
    next.ready = true;
    data = next;
    mode = Mode::Writable;
}
bool Dock::save() const {
    if (mode != Mode::Writable) {
        return mode == Mode::Memory;
    }
    char record[limit] = "v1\n";
    size_t n = 3;
    for (size_t i = 0; i < 3 + kAppsMax; ++i) {
        const char *id = i < 3 ? data.pins[i] : data.recent[i - 3];
        if (!*id) {
            continue;
        }
        record[n++] = i < 3 ? '+' : '-';
        size_t len = strlen(id);
        memcpy(record + n, id, len);
        n += len;
        record[n++] = '\n';
    }
    return storage::DurableText::replace(root_, NBT_FS_MANAGER_DOCK_NEXT, NBT_FS_MANAGER_DOCK,
                                         "manager", core::Span<const char>(record, n))
        .ok();
}
void Dock::reconcile(const UiController &ui) {
    if (!data.ready && !ui.appCount) {
        return;
    }
    bool changed = !data.ready;
    if (!data.ready) {
        for (size_t i = 0; i < 3 && i < ui.appCount; ++i) {
            strcpy(data.pins[i], ui.apps[ui.appMenu.appAt(i, ui.appCount)]);
        }
        data.ready = true;
    }
    for (size_t i = 3 + kAppsMax; i > 0; --i) {
        bool pin = i <= 3;
        Id *list = pin ? data.pins : data.recent;
        size_t index = pin ? i - 1 : i - 4;
        if (list[index][0] && ui.appIndex(list[index]) >= ui.appCount) {
            remove(list, pin ? 3u : kAppsMax, index);
            changed = true;
        }
    }
    if (changed && !save()) {
        nbt_logf("cannot save dock inventory");
    }
}
void Dock::used(const UiController &ui, const char *id) {
    if (!data.ready || ui.appIndex(id) >= ui.appCount) {
        return;
    }
    size_t i = find(data.recent, kAppsMax, id);
    if (!i) {
        return;
    }
    if (i == kAppsMax) {
        --i;
    }
    memmove(data.recent + 1, data.recent, i * sizeof(Id));
    strcpy(data.recent[0], id);
    if (!save()) {
        nbt_logf("cannot save recent apps");
    }
}
const char *Dock::label(const char *id) const {
    return text(find(data.pins, 3, id) < 3 ? T_DOCK_UNPIN
                : data.pins[2][0]          ? T_DOCK_REPLACE
                                           : T_DOCK_PIN);
}
bool Dock::toggle(const char *id) {
    if (!nbt_token_valid(id, kIdMax, 0)) {
        return false;
    }
    Data previous = data;
    size_t index = find(data.pins, 3, id);
    if (index < 3) {
        remove(data.pins, 3, index);
    } else {
        index = find(data.pins, 3, "");
        strcpy(data.pins[index < 3 ? index : 2], id);
    }
    data.ready = true;
    if (save()) {
        return true;
    }
    data = previous;
    return false;
}
// One-based presentation positions. Zero reserves a link to the full list.
void Dock::slots(const UiController &ui, unsigned char out[5]) const {
    memset(out, 0, 5);
    size_t slot = 3;
    for (size_t i = 0; i < 3 + kAppsMax && slot < 5; ++i) {
        const char *id = i < 3 ? data.pins[i] : data.recent[i - 3];
        if (!*id || (i >= 3 && find(data.pins, 3, id) < 3)) {
            continue;
        }
        size_t pos = ui.appMenu.positionOf(ui.appIndex(id), ui.appCount);
        if (pos < ui.appCount) {
            out[i < 3 ? i : slot++] = static_cast<unsigned char>(pos + 1);
        }
    }
}
void Dock::normalize(UiController &ui) const {
    if (ui.screen != Apps || !orbitSelected() || !ui.appMenu.icons() || ui.appMenu.picked() ||
        ui.focus >= ui.appCount) {
        return;
    }
    unsigned char visible[5];
    slots(ui, visible);
    for (auto i : visible) {
        if (i == ui.focus + 1) {
            return;
        }
    }
    ui.focus = step(ui, true);
}
size_t Dock::step(const UiController &ui, bool forward) const {
    unsigned char visible[5];
    slots(ui, visible);
    size_t sequence[7], n = 0;
    for (auto index : visible) {
        if (index) {
            sequence[n++] = index - 1;
        }
    }
    sequence[n++] = ui.appCount + 1;
    sequence[n++] = ui.appCount;
    for (size_t i = 0; i < n; ++i) {
        if (sequence[i] == ui.focus) {
            return sequence[(i + (forward ? 1 : n - 1)) % n];
        }
    }
    return sequence[forward ? 0 : n - 1];
}
} // namespace gui
} // namespace nbt
