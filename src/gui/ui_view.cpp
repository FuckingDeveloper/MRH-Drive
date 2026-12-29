// SPDX-License-Identifier: MPL-2.0
/* The view model (nbt/gui/ui_view.hpp): what one frame shows. */
#include "nbt/gui/ui_view.hpp"

#include <stdio.h>
#include <string.h>

namespace nbt {
namespace gui {

const char *screenName(Screen screen) {
    static const char *const names[] = {"loading",
                                        "apps",
                                        "settings",
                                        "pairing",
                                        "review",
                                        "progress",
                                        "result",
                                        "error",
                                        "choice",
                                        "uninstall",
                                        "waiting",
                                        "phone-confirm",
                                        "phones",
                                        "phone-forget",
                                        "restart-idrive",
                                        "status",
                                        "gamepad-test",
                                        "language",
                                        "files",
                                        "file-delete",
                                        "usb-files",
                                        "tools",
                                        "ssh-confirm",
                                        "self-test",
                                        "self-test-run",
                                        "self-test-ask",
                                        "self-test-results",
                                        "restarting",
                                        "settings-sections",
                                        "shortcuts",
                                        "shortcut-pick",
                                        "pair-method"};
    return static_cast<unsigned>(screen) < sizeof(names) / sizeof(names[0]) ? names[screen]
                                                                            : "unknown";
}

// The renderer, vehicle data lease and simulator must agree on the active scene.
bool UiView::showsOrbitRoad() const {
    if (!orbit || installCard || !itemCount || code[0] || progress >= 0 || spinner) {
        return false;
    }
    if (appViewSelector) {
        return screen == Apps && appTiles && (appGrid || lineCount <= 2);
    }
    switch (screen) {
    case SettingsSections:
        return itemCount == 6 || itemCount == 7;
    case Settings:
    case Choice:
    case LanguagePick:
    case Shortcuts:
    case ShortcutPick:
    case PairMethod:
    case Phones:
    case Files:
    case UsbFiles:
    case Tools:
    case Status:
    case SelfTest:
        return true;
    default:
        return false;
    }
}

void UiView::setErrorMessage(const char *message) {
    *this = UiView();
    screen = Error;
    snprintf(title, sizeof(title), "NBT MANAGER");
    snprintf(lines[0], sizeof(lines[0]), "%s", message);
    lineCount = 1;
}

bool Modal::valid() const {
    return !shown || (itemCount <= kModalItems && progress >= -1 && progress <= 100 &&
                      (!itemCount || focus < itemCount));
}

bool Modal::operator==(const Modal &other) const {
    return shown == other.shown && progress == other.progress && itemCount == other.itemCount &&
           focus == other.focus && !memcmp(title, other.title, sizeof(title)) &&
           !memcmp(text, other.text, sizeof(text)) && !memcmp(items, other.items, sizeof(items));
}

bool UiView::valid() const {
    return lineCount <= kLines && itemCount <= kItems && progress >= -1 && progress <= 100 &&
           stepProgress >= -1 && stepProgress <= 100 &&
           (!stepLabel[0] || (progress >= 0 && stepProgress >= 0)) &&
           (!appViewSelector || (appTiles <= kAppsMax && appTiles + 2 == itemCount)) &&
           (!appGrid || appViewSelector) && (!appPicked || (appViewSelector && focus < appTiles)) &&
           installCount <= 4 && (!installCount || installIndex < installCount) &&
           appNameTick <= 40 && (!itemCount || focus < itemCount) && spinAngle >= 0 &&
           spinAngle < 360 && phoneLink >= PhoneLinkUnknown && phoneLink <= PhoneLinkUsb &&
           modal.valid();
}

bool UiView::operator==(const UiView &other) const {
    return installCard == other.installCard && installIcon == other.installIcon &&
           !strcmp(installName, other.installName) &&
           !strcmp(installVersion, other.installVersion) && installCount == other.installCount &&
           installIndex == other.installIndex &&
           !memcmp(installSteps, other.installSteps, sizeof(installSteps)) &&
           screen == other.screen && focus == other.focus && busy == other.busy &&
           theme == other.theme && phoneLink == other.phoneLink && progress == other.progress &&
           stepProgress == other.stepProgress &&
           !memcmp(stepLabel, other.stepLabel, sizeof(stepLabel)) && spinner == other.spinner &&
           spinAngle == other.spinAngle && lineCount == other.lineCount &&
           itemCount == other.itemCount && !memcmp(title, other.title, sizeof(title)) &&
           !memcmp(code, other.code, sizeof(code)) && !memcmp(lines, other.lines, sizeof(lines)) &&
           !memcmp(items, other.items, sizeof(items)) &&
           !memcmp(itemStyle, other.itemStyle, sizeof(itemStyle)) &&
           appViewSelector == other.appViewSelector && appGrid == other.appGrid &&
           !memcmp(dock, other.dock, sizeof(dock)) && orbitPhase == other.orbitPhase &&
           weather.kind == other.weather.kind && weather.celsius == other.weather.celsius &&
           brakeLight == other.brakeLight && orbitPressed == other.orbitPressed &&
           orbitFade == other.orbitFade && orbitPress == other.orbitPress && night == other.night &&
           telemetry == other.telemetry && orbit == other.orbit && orbitIdle == other.orbitIdle &&
           appPicked == other.appPicked && appTiles == other.appTiles &&
           appNameTick == other.appNameTick && motion == other.motion &&
           !strcmp(appControls, other.appControls) &&
           !memcmp(appActive, other.appActive, sizeof(appActive)) &&
           !memcmp(appIcons, other.appIcons, sizeof(appIcons)) && modal == other.modal;
}

} // namespace gui
} // namespace nbt
