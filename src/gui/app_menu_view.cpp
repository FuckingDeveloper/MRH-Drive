// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/app_icons.hpp"
#include "nbt/gui/menu_keys.hpp"
#include "nbt/gui/ui_controller.hpp"
#include "nbt/gui/view_builder.hpp"
#include "nbt/storage/durable_text.hpp"
#include "preference_text.hpp"
#include <errno.h>
#include <string.h>

namespace nbt {
namespace gui {
namespace {

void add(UiView &view, const char *label, ItemStyle style = ItemEntry) {
    const size_t i = view.itemCount++;
    ViewBuilder::formatText(view.items[i], sizeof(view.items[i]), "%s", label);
    view.itemStyle[i] = static_cast<unsigned char>(style);
}

void appLine(UiView &view, const char *label) {
    ViewBuilder::formatText(view.lines[0], sizeof(view.lines[0]), "%s", label);
    view.lineCount = 1;
}

} // namespace

// Independent of the dock and app order, so older versions keep reading both.
void AppMenu::loadNight() {
    auto file = root_.open(NBT_FS_MANAGER_NIGHT, "manager", NULL, NBT_FS_READ);
    if (!file.get()) {
        if (file.status().code() == ENOENT) {
            nightMode_ = Mode::Writable;
        }
        return;
    }
    char record[NightOptions::Count + 4];
    if (!readPreferenceText(file.value().get(), record) || strlen(record) != sizeof(record) - 1 ||
        strncmp(record, "1 ", 2) || record[sizeof(record) - 2] != '\n') {
        return;
    }
    NightOptions saved = {};
    for (size_t i = 0; i < NightOptions::Count; ++i) {
        const int n = record[i + 2] - '0';
        if (n < 0 || n > (i == NightOptions::HideAfter ? 3 : 1)) {
            return;
        }
        saved.value[i] = static_cast<unsigned char>(n);
    }
    night_ = saved;
    nightMode_ = Mode::Writable;
}

bool AppMenu::changeNight(size_t row) {
    if (row >= NightOptions::Count || nightMode_ == Mode::ReadOnly) {
        return false;
    }
    NightOptions next = night_;
    next.value[row] = static_cast<unsigned char>((next.value[row] + 1) %
                                                 (row == NightOptions::HideAfter ? 4 : 2));
    if (nightMode_ == Mode::Writable) {
        char record[NightOptions::Count + 3] = {'1', ' '};
        for (size_t i = 0; i < NightOptions::Count; ++i) {
            record[2 + i] = static_cast<char>('0' + next.value[i]);
        }
        record[sizeof(record) - 1] = '\n';
        if (!storage::DurableText::replace(root_, NBT_FS_MANAGER_NIGHT_NEXT, NBT_FS_MANAGER_NIGHT,
                                           "manager",
                                           core::Span<const char>(record, sizeof(record)))
                 .ok()) {
            return false;
        }
    }
    night_ = next;
    wake();
    return true;
}

bool AppMenu::wake() {
    const bool consumed = hidden_;
    timing_ = hidden_ = false;
    return consumed;
}

void AppMenu::updateIdle(UiView &view, uint64_t now, bool allow) {
    // Background polls, vehicle samples and animation frames are not user input.
    view.night = night_;
    view.orbitIdle = false;
    if (!allow || !night_.seconds() || !view.appGrid || !view.showsOrbitRoad() || view.busy ||
        view.appPicked || view.modal.shown) {
        wake();
        return;
    }
    if (!timing_ || now < idleSince_) {
        idleSince_ = now;
        timing_ = true;
    }
    hidden_ = now - idleSince_ >= night_.seconds() * 1000u;
    view.orbitIdle = hidden_;
}

void appMenuView(const UiController &ui, UiView &view) {
    ViewBuilder::formatText(view.title, sizeof(view.title), "NBT App Manager %s", ui.version);
    view.appViewSelector = ui.appMenu.enabled();
    view.appGrid = view.appViewSelector && ui.appMenu.icons();
    view.appPicked = ui.appMenu.picked();
    view.orbitPressed = view.orbit && view.appGrid && ui.holding && ui.holdKey == KeySelect;
    if (view.orbit) {
        ui.appMenu.dock.slots(ui, view.dock);
        if (view.appPicked) {
            view.appGrid = false;
        }
    }
    view.appTiles = view.appViewSelector ? ui.appCount : 0;
    const char *focusedName = NULL;
    const char *focusedStatus = NULL;
    for (size_t i = 0; i < ui.appCount; ++i) {
        const size_t index = ui.appMenu.appAt(i, ui.appCount);
        const char *id = ui.apps[index];
        const char *note = rowNote(ui, index);
        if (note && !strcmp(note, "Connected")) {
            note = text(T_CONNECTED_STATUS);
        }
        const unsigned char artwork = view.appViewSelector ? appIcon(id) : 0;
        const char *label = artwork ? appIconName(artwork) : id;
        view.appIcons[i] = artwork;
        view.appActive[i] = view.appViewSelector && ui.runs(index);
        if (note && !view.appViewSelector) {
            char full[kItemTextMax + 1];
            ViewBuilder::formatText(full, sizeof(full), "%s  (%s)", label, note);
            add(view, full);
        } else {
            add(view, label);
        }
        if (i == ui.focus) {
            focusedName = label;
            focusedStatus = note;
        }
    }
    add(view, text(T_SETTINGS), ItemAction);
    if (view.appViewSelector) {
        add(view, text(view.appGrid ? T_APP_LIST : T_APP_ICONS), ItemAction);
        if (view.appPicked && focusedName) {
            textf(view.lines[0], sizeof(view.lines[0]), T_APP_MOVING, focusedName);
            view.lineCount = 1;
            textf(view.appControls, sizeof(view.appControls), T_APP_MOVE_HINT);
        } else {
            if (focusedStatus) {
                if (view.orbit && view.appGrid) {
                    appLine(view, focusedStatus);
                } else {
                    textf(view.lines[0], sizeof(view.lines[0]), T_APP_WITH_STATUS, focusedName,
                          focusedStatus);
                }
                view.lineCount = 1;
            } else if (!ui.appCount) {
                appLine(view, text(T_NO_APPS));
            } else if (!view.orbit || view.appGrid) {
                appLine(view, text(T_APP_HOLD_HINT));
            }
            if (focusedStatus) {
                textf(view.appControls, sizeof(view.appControls), T_APP_HOLD_HINT);
            }
        }
    } else {
        appLine(view, text(ui.appCount ? T_MENU_HINT : T_NO_APPS));
    }
    menuDialog(ui, view);
}

} // namespace gui
} // namespace nbt
