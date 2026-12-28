// SPDX-License-Identifier: MPL-2.0
#include "home.hpp"
#include "nbt/gui/settings_sections.hpp"
#include "nbt/gui/ui_renderer.hpp"
#include "session.hpp"
#import <Foundation/Foundation.h>

namespace nbt {
namespace ui {
// preview.mk compiles the pinned SDK theme once with this alternate name.
// The archive member with the original definition is then unneeded.
const Palette &originalPalette(Theme theme);
namespace {
Palette custom;
char title[64];
bool loaded, hints;
preview::Design selected = preview::Apple;
char clockLabel[6] = "09:35";
char dateLabel[64] = "Saturday   |   Jun 29";
const nbt::gui::UiView *active;
uint64_t nextCheck;
} // namespace

const Palette &palette(Theme theme) {
    if (selected == preview::Stock || theme != kThemeBmw ||
        (selected == preview::Orbit && active && active->appGrid)) {
        return originalPalette(theme);
    }
    if (selected == preview::Apple && loaded) {
        return custom;
    }
    return preview::colors(selected);
}
} // namespace ui
} // namespace nbt

namespace preview {
using namespace nbt::ui;

static bool readStyle(NSData *data) {
    id styles = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    if (![styles isKindOfClass:NSDictionary.class]) {
        return false;
    }
    NSString *name = styles[@"title"];
    if (![name isKindOfClass:NSString.class] || !name.length ||
        ![name canBeConvertedToEncoding:NSASCIIStringEncoding] || name.length >= sizeof(title)) {
        return false;
    }
    NSNumber *show = styles[@"showHints"];
    if (show && ![show isKindOfClass:NSNumber.class]) {
        return false;
    }
    Palette next = originalPalette(kThemeBmw);
    next.radius = 10;
    const struct {
        NSString *key;
        uint32_t *field;
    } fields[] = {{@"background", &next.background},
                  {@"foreground", &next.foreground},
                  {@"panel", &next.panel},
                  {@"deep", &next.deep},
                  {@"muted", &next.muted},
                  {@"highlight", &next.highlight},
                  {@"highlight_fade", &next.highlight_fade},
                  {@"accent", &next.accent},
                  {@"rule", &next.rule},
                  {@"dialog", &next.dialog},
                  {@"track", &next.track},
                  {@"action", &next.action},
                  {@"action_highlight", &next.action_highlight}};
    for (const auto &field : fields) {
        NSString *color = styles[field.key];
        if (![color isKindOfClass:NSString.class] || color.length != 6 ||
            strspn(color.UTF8String, "0123456789abcdefABCDEF") != 6) {
            return false;
        }
        *field.field = static_cast<uint32_t>(strtoul(color.UTF8String, nullptr, 16));
    }
    snprintf(title, sizeof(title), "%s", name.UTF8String);
    hints = show.boolValue;
    custom = next;
    return true;
}

Design design() {
    return selected;
}
const char *calendarText() {
    return dateLabel;
}
const char *clockText() {
    return clockLabel;
}
void choose(Design d) {
    selected = d;
    nbt::gui::UiRenderer::invalidate();
}

const nbt::gui::UiView &currentView() {
    return *active;
}

void Session::applyStyle(uint64_t now) {
    active = &view;
    if (view.screen == nbt::gui::Settings && ui.managerSettings() &&
        ui.settingsSection == nbt::gui::SectionDisplay && view.lineCount) {
        snprintf(view.lines[view.lineCount - 1], sizeof(view.lines[0]), "Preview   /   0 - 7");
    }
    if (now >= nextCheck) {
        nextCheck = now + 250;
        NSString *path = @"tools/macos/drive.json";
        static NSData *previous;
        NSData *data = [NSData dataWithContentsOfFile:path];
        if (data && ![previous isEqualToData:data]) {
            previous = data;
            if (readStyle(data)) {
                loaded = true;
                nbt::gui::UiRenderer::invalidate();
                dirty = true;
            } else {
                fprintf(stderr, "Invalid drive.json. Keeping the last valid palette.\n");
            }
        }
    }
    if ((selected == Nimbus || selected == Horizon || selected == Slate) &&
        view.screen == nbt::gui::Apps && liveClock) {
        time_t t = time(nullptr);
        struct tm local;
        char value[6], date[64];
        if (localtime_r(&t, &local) && strftime(value, sizeof(value), "%H:%M", &local) &&
            strftime(date, sizeof(date), "%A   |   %b %e", &local) &&
            (strcmp(value, clockLabel) || strcmp(date, dateLabel))) {
            strcpy(clockLabel, value);
            strcpy(dateLabel, date);
            dirty = true;
            nbt::gui::UiRenderer::invalidate();
        }
    }
    if (loaded && useHome() && view.theme == kThemeBmw && view.screen == nbt::gui::Apps) {
        snprintf(view.title, sizeof(view.title), "%s", title);
    }
}

bool showHints() {
    return nbt::ui::hints;
}
bool useHome() {
    return selected != Stock;
}
} // namespace preview
