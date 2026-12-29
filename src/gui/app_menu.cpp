// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/app_menu.hpp"

#include "nbt/gui/app_hint.hpp"
#include "nbt/gui/app_icons.hpp"
#include "nbt/gui/menu_keys.hpp"
#include "nbt/gui/theme.hpp"
#include "nbt/gui/ui_controller.hpp"
#include "nbt/log.h"
#include "nbt/platform/unit.hpp"
#include "nbt/storage/durable_text.hpp"
#include "nbt/util.h"

#include "preference_text.hpp"
#include <errno.h>
#include <string.h>
#include <strings.h>

namespace nbt {
namespace gui {
namespace {

const size_t kRecordSize = 6 + kAppsMax * (kIdMax + 1);

char *line(char *&next) {
    char *value = next;
    char *end = strchr(value, '\n');
    if (!end) {
        return NULL;
    }
    *end = 0;
    next = end + 1;
    return value;
}

const char *name(const char *id) {
    const unsigned char artwork = appIcon(id);
    return artwork ? appIconName(artwork) : id;
}

} // namespace

void AppMenu::start(const char *root) {
    appIconsStart(root);
    loadPreferences(root);
}

void AppMenu::loadPreferences(const char *root) {
    wake();
    dock.start(root);
    enabled_ = icons_ = true;
    savedCount_ = 0;
    pickedFrom_ = kAppsMax;
    hint_ = true;
    night_ = NightOptions();
    nightMode_ = mode_ = root ? Mode::ReadOnly : Mode::Memory;
    if (!root || !root_.initialize(root).ok()) {
        return;
    }
    loadNight();
    hint_ = appHintDue(root_);
    auto file = root_.open(NBT_FS_MANAGER_APP_MENU, "manager", NULL, NBT_FS_READ);
    if (!file.get()) {
        if (file.status().code() == ENOENT) {
            mode_ = Mode::Writable;
        }
        return;
    }
    char record[kRecordSize + 1];
    if (!readPreferenceText(file.value().get(), record)) {
        return;
    }
    char *next = record;
    const char *mode = line(next);
    if (!mode || (strcmp(mode, "icons") && strcmp(mode, "list"))) {
        return;
    }
    size_t count = 0;
    while (*next) {
        const char *id = line(next);
        if (!id || !nbt_token_valid(id, kIdMax, 0) || count == kAppsMax) {
            return;
        }
        for (size_t i = 0; i < count; ++i) {
            if (!strcmp(ids_[i], id)) {
                return;
            }
        }
        strcpy(ids_[count++], id);
    }
    icons_ = !strcmp(mode, "icons");
    savedCount_ = count;
    mode_ = Mode::Writable;
}

bool AppMenu::save(bool icons, const UiController *ordered) {
    if (mode_ == Mode::ReadOnly) {
        return false;
    }
    const size_t count = ordered ? ordered->appCount : 0;
    if (mode_ == Mode::Writable) {
        char record[kRecordSize];
        const char *mode = icons ? "icons\n" : "list\n";
        size_t used = strlen(mode);
        memcpy(record, mode, used);
        for (size_t i = 0; i < count; ++i) {
            const char *id = ordered->apps[order_[i]];
            const size_t len = strlen(id);
            memcpy(record + used, id, len);
            used += len;
            record[used++] = '\n';
        }
        const auto result = storage::DurableText::replace(root_, NBT_FS_MANAGER_APP_MENU_NEXT,
                                                          NBT_FS_MANAGER_APP_MENU, "manager",
                                                          core::Span<const char>(record, used));
        if (!result.ok()) {
            nbt_logf("app menu: cannot save preferences (errno %d)", result.code());
            return false;
        }
    }
    icons_ = icons;
    savedCount_ = count;
    for (size_t i = 0; i < count; ++i) {
        strcpy(ids_[i], ordered->apps[order_[i]]);
    }
    return true;
}

void AppMenu::reconcile(UiController &ui) {
    if (!enabled_) {
        return;
    }
    pickedFrom_ = kAppsMax;
    bool seen[kAppsMax] = {};
    size_t filled = 0;
    for (size_t i = 0; i < savedCount_; ++i) {
        const size_t index = ui.appIndex(ids_[i]);
        if (index < ui.appCount) {
            order_[filled++] = static_cast<unsigned char>(index);
            seen[index] = true;
        }
    }
    const bool changed = filled != savedCount_ || filled != ui.appCount;
    const size_t firstNew = filled;
    for (size_t i = 0; i < ui.appCount; ++i) {
        if (seen[i]) {
            continue;
        }
        size_t at = filled++;
        const char *label = name(ui.apps[i]);
        while (at > firstNew && strcasecmp(name(ui.apps[order_[at - 1]]), label) > 0) {
            order_[at] = order_[at - 1];
            --at;
        }
        order_[at] = static_cast<unsigned char>(i);
    }
    dock.reconcile(ui);
    if (savedCount_ && changed && !save(icons_, &ui)) {
        ui.setNotice(text(T_CANNOT_SAVE_SETTING));
    }
}

bool AppMenu::reset(UiController &ui) {
    if (!save(icons_, NULL)) {
        return false;
    }
    reconcile(ui);
    return true;
}

bool AppMenu::settingsPush(size_t focus) const {
    return !platform::unit().starterCfg && pickedFrom_ == focus;
}

bool AppMenu::canPick(size_t apps) const {
    return apps >= (platform::unit().starterCfg ? 2u : 1u);
}

bool AppMenu::pick(UiController &ui) {
    if (!enabled_ || !canPick(ui.appCount) || ui.focus >= ui.appCount || picked()) {
        return false;
    }
    pickedFrom_ = ui.focus;
    return true;
}

void AppMenu::move(size_t from, size_t to) {
    const unsigned char picked = order_[from];
    while (from != to) {
        const size_t next = from < to ? from + 1 : from - 1;
        order_[from] = order_[next];
        from = next;
    }
    order_[to] = picked;
}

void AppMenu::leave(size_t focus) {
    wake();
    if (picked() && focus < kAppsMax) {
        move(focus, pickedFrom_);
    }
    pickedFrom_ = kAppsMax;
}

size_t AppMenu::appAt(size_t position, size_t count) const {
    return enabled_ && position < count ? order_[position] : position;
}

size_t AppMenu::positionOf(size_t index, size_t count) const {
    if (index >= count) {
        return count;
    }
    for (size_t i = 0; i < count; ++i) {
        if (appAt(i, count) == index) {
            return i;
        }
    }
    return 0;
}

bool AppMenu::press(UiController &ui, Key key) {
    if (wake()) {
        return true;
    }
    if (!enabled_) {
        return false;
    }
    size_t &focus = ui.focus;
    const size_t count = ui.appCount;
    if (picked()) {
        if (key == KeyUp || key == KeyDown) {
            const size_t to = key == KeyUp ? (focus ? focus - 1 : 0) : focus + 1;
            if (to < count) {
                move(focus, to);
                focus = to;
            }
        } else if (key == KeyBack) {
            const size_t old = focus;
            focus = pickedFrom_;
            leave(old);
        } else if (key == KeySelect) {
            const bool settings = settingsPush(focus);
            if (pickedFrom_ != focus && !save(icons_, &ui)) {
                move(focus, pickedFrom_);
                focus = pickedFrom_;
                ui.setNotice(text(T_CANNOT_SAVE_SETTING));
            }
            pickedFrom_ = kAppsMax;
            dock.normalize(ui);
            if (settings) {
                (void)optionKey(ui);
            }
        }
        return true;
    }
    const size_t selector = items(count) - 1;
    if (key == KeyUp || key == KeyDown) {
        ui.holding = 0;
        if (icons_ && orbitSelected()) {
            focus = dock.step(ui, key == KeyDown);
            return true;
        }
        // Traverse apps, then the header left to right: selector, Settings.
        size_t position = focus < count ? focus : focus == selector ? count : selector;
        position = key == KeyUp ? (position ? position - 1 : selector)
                                : (position == selector ? 0 : position + 1);
        focus = position < count ? position : position == count ? selector : count;
        return true;
    }
    if (key != KeySelect || focus != selector) {
        return false;
    }
    if (ui.inputBusy() || ui.stopping) {
        return true;
    }
    ui.holding = 0;
    if (!save(!icons_, savedCount_ ? &ui : NULL)) {
        ui.setNotice(text(T_CANNOT_SAVE_SETTING));
    }
    return true;
}

bool AppMenu::tap(UiController &ui, size_t item, bool hold) {
    if (!enabled_) {
        return false;
    }
    if (wake() || ui.trialSinceMs || ui.launching[0] || item >= items(ui.appCount)) {
        return true;
    }
    ui.holding = 0;
    if (picked()) {
        if (item < ui.appCount) {
            move(ui.focus, item);
            ui.focus = item;
            (void)press(ui, KeySelect);
        }
        return true;
    }
    ui.focus = item;
    if (hold) {
        if (!ui.inputBusy() && !ui.stopping) {
            (void)pick(ui);
        }
        return true;
    }
    ui.press(KeySelect);
    ui.release(KeySelect);
    return true;
}

} // namespace gui
} // namespace nbt
