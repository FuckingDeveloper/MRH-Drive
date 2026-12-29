// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/menu_keys.hpp"
#include "nbt/gui/settings_sections.hpp"
#include "nbt/gui/ui_controller.hpp"

#include <fstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

using namespace nbt::gui;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static void inventory(UiController &ui, const char *apps) {
    ui.outstanding = R_LIST;
    CHECK(!ui.reply(apps, 1));
    ui.queued = R_NONE;
    ui.go(Apps);
}

static void order(UiController &ui, const char *a, const char *b, const char *c) {
    CHECK(!strcmp(ui.apps[ui.appMenu.appAt(0, ui.appCount)], a));
    CHECK(!strcmp(ui.apps[ui.appMenu.appAt(1, ui.appCount)], b));
    CHECK(!strcmp(ui.apps[ui.appMenu.appAt(2, ui.appCount)], c));
}

static void hold(UiController &ui, Key key) {
    CHECK(ui.press(key) == 1);
    ui.clockMs += kHoldMs;
    advanceHold(ui, ui.clockMs);
    ui.release(key);
}

static void roadMenus() {
    UiView v = {};
    v.orbit = true;
    v.progress = -1;
    v.itemCount = 1;
    for (Screen screen : {Settings, Choice, LanguagePick, Shortcuts, ShortcutPick, PairMethod,
                          Phones, Files, UsbFiles, Tools, Status, SelfTest}) {
        v.screen = screen;
        CHECK(v.showsOrbitRoad());
    }
    for (Screen screen : {Pairing, PhoneConfirm, Progress, Uninstall, SelfTestRun, FileDelete}) {
        v.screen = screen;
        CHECK(!v.showsOrbitRoad());
    }
    v.screen = Settings;
    v.orbit = false;
    CHECK(!v.showsOrbitRoad());
    v.orbit = true;
    v.progress = 50;
    CHECK(!v.showsOrbitRoad());
    v.progress = -1;
    v.itemCount = 0;
    CHECK(!v.showsOrbitRoad());
}

static void idleHome(UiController &ui, UiView v) {
    v.orbit = true;
    auto &menu = ui.appMenu;
    for (Key key : {KeySelect, KeyOption, KeyUp, KeyDown, KeyBack}) {
        menu.updateIdle(v, 0, true);
        menu.updateIdle(v, 9999, true);
        CHECK(!v.orbitIdle);
        menu.updateIdle(v, 10000, true);
        CHECK(v.orbitIdle && ui.press(key) == 1);
        ui.release(key);
        CHECK(!ui.holding && !ui.focus && !ui.wantsExit() && ui.queued == R_NONE);
        menu.updateIdle(v, 10001, true);
        CHECK(!v.orbitIdle);
    }
    menu.updateIdle(v, 21000, true);
    CHECK(v.orbitIdle && menu.tap(ui, 1, true));
    CHECK(!ui.focus && !menu.picked() && !ui.holding);
    // Each blocking state cancels the timer, even if the old deadline passed.
    auto blocked = [&](UiView other) {
        menu.updateIdle(v, 0, true);
        menu.updateIdle(other, 14000, true);
        CHECK(!other.orbitIdle);
        menu.updateIdle(v, 16000, true);
        CHECK(!v.orbitIdle);
    };
    UiView other = v;
    other.modal.shown = 1;
    blocked(other);
    other = v;
    other.appPicked = true;
    blocked(other);
    other = v;
    other.busy = 1;
    blocked(other);
    other = v;
    other.orbit = false;
    blocked(other);
    v.appGrid = false;
    menu.updateIdle(v, 30000, true);
    CHECK(!v.orbitIdle);
    v.appGrid = true;
    menu.updateIdle(v, 30000, false);
    menu.updateIdle(v, 50000, true);
    CHECK(!v.orbitIdle);
    menu.updateIdle(v, 60000, true);
    CHECK(v.orbitIdle && ui.home() == 1 && ui.wantsExit());
    ui.exitRequested = 0;
    menu.wake();
}

static void nightProfile(const std::string &root) {
    const auto path = root + "/manager/night-vision";
    AppMenu menu;
    menu.loadPreferences(root.c_str());
    CHECK(menu.night().seconds() == 10 && !menu.changeNight(NightOptions::Count));
    CHECK(menu.changeNight(NightOptions::HideAfter) && menu.night().seconds() == 30);
    menu.loadPreferences(root.c_str());
    CHECK(menu.night().seconds() == 30);
    CHECK(menu.changeNight(NightOptions::HideAfter) && !menu.night().seconds());
    UiView v = {};
    v.screen = Apps;
    v.appGrid = v.appViewSelector = v.orbit = true;
    v.appTiles = v.itemCount = 1;
    v.progress = -1;
    menu.updateIdle(v, 0, true);
    menu.updateIdle(v, 90000, true);
    CHECK(!v.orbitIdle);
    CHECK(menu.changeNight(NightOptions::HideAfter));
    menu.updateIdle(v, 90000, true);
    menu.updateIdle(v, 94999, true);
    CHECK(!v.orbitIdle);
    menu.updateIdle(v, 95000, true);
    CHECK(v.orbitIdle);
    const auto temp = path + ".next";
    CHECK(!mkdir(temp.c_str(), 0700));
    CHECK(!menu.changeNight(NightOptions::Gear) && !menu.night().value[NightOptions::Gear]);
    CHECK(!rmdir(temp.c_str()));
    menu.loadPreferences(root.c_str());
    CHECK(menu.night().seconds() == 5 && !menu.night().value[NightOptions::Gear]);
    for (const char *bytes : {"1 02000\n", "2 00000\n", "1 00000\nx", "1 0000", ""}) {
        std::ofstream(path) << bytes;
        menu.loadPreferences(root.c_str());
        CHECK(menu.night().seconds() == 10 && !menu.changeNight(NightOptions::Road));
        std::ifstream in(path);
        CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == bytes);
    }
    CHECK(!unlink(path.c_str()));
}

int main() {
    roadMenus();
    const unsigned columns[] = {1, 1, 2, 3, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5};
    for (size_t i = 0; i < sizeof(columns) / sizeof(columns[0]); ++i) {
        CHECK(appColumns(i) == columns[i]);
    }
    char tmp[] = "/tmp/nbt-app-menu-XXXXXX";
    CHECK(mkdtemp(tmp));
    const std::string root(tmp), manager = root + "/manager", state = root + "/state",
                                 stateManager = state + "/manager",
                                 preference = manager + "/app-menu";
    CHECK(!mkdir(manager.c_str(), 0700) && !mkdir(state.c_str(), 0700) &&
          !mkdir(stateManager.c_str(), 0700));
    nightProfile(root);
    const char apps[] = "APPS\t3\tsnes9x\tdoom\tandroid-auto";
    UiController ui;
    ui.appMenu.start(root.c_str());
    inventory(ui, apps);
    CHECK(ui.appMenu.icons());
    order(ui, "android-auto", "doom", "snes9x");

    ui.running[ui.appIndex("android-auto")] = 1;
    strcpy(ui.appStatus[ui.appIndex("android-auto")], "Connecting");
    UiView view;
    CHECK(ui.view(view).ok() && view.appGrid && view.appActive[0] &&
          strstr(view.lines[0], "Connecting"));
    idleHome(ui, view);
    hold(ui, KeySelect);
    CHECK(ui.appMenu.picked() && ui.queued == R_NONE);
    CHECK(ui.press(KeyDown) == 1);
    order(ui, "doom", "android-auto", "snes9x");
    CHECK(ui.press(KeyBack) == 1);
    order(ui, "android-auto", "doom", "snes9x");
    CHECK(!ui.appMenu.picked() && ui.focus == 0);

    CHECK(ui.press(KeyOption) == 1 && ui.queued == R_NONE);
    CHECK(ui.release(KeyOption) == 1 && ui.queued == R_SETTINGS);
    CHECK(!strcmp(ui.settingsApp, "android-auto"));
    ui.queued = R_NONE;
    hold(ui, KeyOption);
    CHECK(ui.queued == R_STOP && !strcmp(ui.target, "android-auto"));
    ui.queued = R_NONE;

    CHECK(ui.press(KeyUp) == 1 && ui.focus == 3);
    CHECK(ui.press(KeyUp) == 1 && ui.focus == 4);
    CHECK(ui.press(KeySelect) == 1 && !ui.appMenu.icons());
    CHECK(ui.press(KeyDown) == 1 && ui.focus == 3);
    CHECK(ui.press(KeyDown) == 1 && ui.focus == 0);
    hold(ui, KeySelect);
    CHECK(ui.appMenu.picked() && ui.queued == R_NONE);
    CHECK(ui.press(KeyDown) == 1 && ui.press(KeySelect) == 1 && !ui.appMenu.picked());
    order(ui, "doom", "android-auto", "snes9x");

    UiController reopened;
    reopened.appMenu.start(root.c_str());
    inventory(reopened, "APPS\t3\tandroid-auto\tdoom\tdiagnostics");
    CHECK(!reopened.appMenu.icons());
    order(reopened, "doom", "android-auto", "diagnostics");
    strcpy(reopened.settingsApp, "manager");
    reopened.go(SettingsSections);
    reopened.focus = kSettingsSections;
    CHECK(reopened.view(view).ok() && !strcmp(view.items[view.focus], "Reset apps order"));
    CHECK(reopened.press(KeySelect) == 1 && reopened.screen == SettingsSections);
    order(reopened, "android-auto", "diagnostics", "doom");

    UiController reset;
    reset.appMenu.start(root.c_str());
    inventory(reset, "APPS\t3\tdoom\tandroid-auto\tdiagnostics");
    CHECK(!reset.appMenu.icons());
    order(reset, "android-auto", "diagnostics", "doom");
    reset.focus = 2;
    CHECK(reset.press(KeySelect) == 1 && reset.holding);
    CHECK(reset.appMenu.tap(reset, 1, true) && reset.appMenu.picked() && !reset.holding);
    CHECK(reset.release(KeySelect) == 0 && reset.queued == R_NONE);
    CHECK(reset.appMenu.tap(reset, 0, false) && !reset.appMenu.picked());
    order(reset, "diagnostics", "android-auto", "doom");

    // A malformed or temporarily unreadable record is not a new profile.
    const std::string duplicate = "icons\ndoom\ndoom\n";
    const std::string valid = "list\ndoom\nandroid-auto\nsnes9x\n";
    auto failedChange = [&](const std::string &bytes, bool denyRead) {
        std::ofstream(preference) << bytes;
        CHECK(!chmod(preference.c_str(), denyRead ? 0000 : 0600));
        UiController blocked;
        blocked.appMenu.start(root.c_str());
        inventory(blocked, apps);
        CHECK(blocked.appMenu.icons());
        blocked.focus = blocked.appCount + 1;
        CHECK(blocked.press(KeySelect) && blocked.notice[0] && blocked.appMenu.icons());
        CHECK(!blocked.appMenu.reset(blocked));
        CHECK(!chmod(preference.c_str(), 0600));
        std::ifstream in(preference);
        CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == bytes);
    };
    failedChange(duplicate, false);
    if (geteuid() != 0) {
        failedChange(valid, true);
    }

    std::ofstream(preference) << valid;
    const auto pending = preference + ".next";
    CHECK(!mkdir(pending.c_str(), 0700));
    UiController blocked;
    blocked.appMenu.start(root.c_str());
    inventory(blocked, apps);
    blocked.focus = blocked.appCount + 1;
    CHECK(blocked.press(KeySelect) && !blocked.appMenu.icons() && blocked.notice[0]);
    CHECK(blocked.press(KeySelect) && !blocked.notice[0]);
    CHECK(!blocked.appMenu.reset(blocked));
    blocked.focus = 0;
    CHECK(blocked.appMenu.pick(blocked));
    CHECK(blocked.press(KeyDown) && blocked.press(KeySelect));
    CHECK(!blocked.appMenu.picked() && blocked.focus == 0);
    order(blocked, "doom", "android-auto", "snes9x");
    CHECK(!rmdir(pending.c_str()));
    blocked.appMenu.start(root.c_str());
    inventory(blocked, apps);
    CHECK(!blocked.appMenu.icons());
    order(blocked, "doom", "android-auto", "snes9x");

    CHECK(!unlink((manager + "/dock").c_str()));
    CHECK(!unlink(preference.c_str()) && !unlink((stateManager + "/sync").c_str()));
    CHECK(!rmdir(stateManager.c_str()) && !rmdir(state.c_str()) && !rmdir(manager.c_str()) &&
          !rmdir(root.c_str()));
    puts("app-menu-test: OK");
}
