// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/settings_sections.hpp"

#include "nbt/gui/language_ui.hpp"
#include "nbt/gui/theme.hpp"
#include "nbt/gui/view_builder.hpp"

#include <stdio.h>

namespace nbt {
namespace gui {

bool nightPress(UiController &ui, Key key) {
    if (ui.settingsSection == SectionNight) {
        ui.message[0] = 0;
        if (key == KeyBack) {
            ui.settingsSection = SectionDisplay;
            ui.focus = ui.managerEntry(orbitSelected() ? EntryNight : EntryLanguage);
        } else if (key == KeyUp && ui.focus) {
            --ui.focus;
        } else if (key == KeyDown && ui.focus + 1 < NightOptions::Count) {
            ++ui.focus;
        } else if (key == KeySelect && !ui.appMenu.changeNight(ui.focus)) {
            textf(ui.message, sizeof(ui.message), T_CANNOT_SAVE_SETTING);
        }
        return true;
    }
    if (key == KeySelect && ui.focus == ui.managerEntry(EntryNight) && orbitSelected()) {
        ui.message[0] = 0;
        ui.settingsSection = SectionNight;
        ui.focus = 0;
        return true;
    }
    return false;
}

void nightPage(const UiController &ui, UiView &v) {
    const auto &style = ui.appMenu.night();
    const TextId labels[] = {T_NIGHT_TIMEOUT, T_NIGHT_TRANSITIONS, T_NIGHT_ROAD, T_NIGHT_UNITS,
                             T_NIGHT_GEAR};
    textf(v.title, sizeof(v.title), T_NIGHT_NAME);
    char delay[16];
    snprintf(delay, sizeof(delay), "%u %s", style.seconds(),
             currentLanguage() == model::LangRu ? "с" : "s");
    for (size_t i = 0; i < NightOptions::Count; ++i) {
        const char *value = text(style.value[i] ? T_VALUE_OFF : T_VALUE_ON);
        if (i == NightOptions::HideAfter) {
            value = style.seconds() ? delay : text(T_VALUE_OFF);
        } else if (i == NightOptions::Units) {
            value = style.value[i] ? "mph" : (currentLanguage() == model::LangRu ? "км/ч" : "km/h");
        }
        if (i != NightOptions::HideAfter && i != NightOptions::Units) {
            v.itemStyle[v.itemCount] = style.value[i] ? ItemOff : ItemOn;
        }
        textf(v.items[v.itemCount], sizeof(v.items[0]), labels[i]);
        ViewBuilder::formatText(v.itemValue[v.itemCount++], sizeof(v.itemValue[0]), "%s", value);
    }
}

} // namespace gui
} // namespace nbt
