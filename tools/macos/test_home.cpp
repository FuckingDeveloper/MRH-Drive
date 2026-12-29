// SPDX-License-Identifier: MPL-2.0
#include "home.hpp"
#include "nbt/gui/ui_renderer.hpp"
#include "nbt/ui/draw.hpp"
#include "nbt/ui/motion.hpp"
#include "session.hpp"
#include "test_dock.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

// These modes run in separate processes, like a --watch rebuild.
static int checkDisplay(const char *mode, const char *root) {
    using namespace nbt::gui;
    unsetenv("NBT_LANGUAGE");
    unsetenv("NBT_THEME");
    unsetenv("MRH_STOCK");
    unsetenv("NBT_SIM_ROOT");
    setenv("NBT_SIM_APPS", "a,b,c,d,e", 1);
    if (!strcmp(mode, "override")) {
        setenv("NBT_THEME", "slate", 1);
        setenv("NBT_LANGUAGE", "fr", 1);
    }
    auto session = std::make_shared<preview::Session>();
    auto &s = *session;
    assert(s.start());
    s.restore(root);
    const bool motionAtStart = nbt::ui::motion();
    if (strcmp(mode, "layout-save")) {
        nbt::ui::set_motion(false);
    }
    uint64_t now = 10000;
    auto settle = [&] {
        for (int i = 0; i < 10; ++i, now += 10) {
            int result = s.tick(now);
            assert(result == 0 || result == 1);
        }
    };
    auto press = [&](Key key) {
        s.ui.press(key);
        s.ui.release(key);
        settle();
    };
    settle();
    if (!strcmp(mode, "shortcuts")) {
        s.switchTheme(preview::Orbit);
        settle();
        press(KeyOption);
        assert(s.view.screen == Settings && s.ui.dockEntry());
        auto selectRow = [&](size_t row) {
            assert(row < s.ui.itemCount());
            for (size_t i = 0; i < s.ui.itemCount() && s.ui.focus != row; ++i) {
                press(KeyDown);
            }
            assert(s.view.focus == row);
        };
        selectRow(s.ui.dockItem());
        s.switchTheme(preview::Apple);
        settle();
        assert(s.ui.focus == s.ui.autostartItem() && s.view.focus == s.ui.focus);
        selectRow(s.ui.uninstallItem());
        for (auto theme : {preview::Orbit, preview::Apple}) {
            s.switchTheme(theme);
            settle();
            assert(s.ui.focus == s.ui.uninstallItem() && s.view.focus == s.ui.focus);
        }
        press(KeySelect);
        assert(s.view.screen == Uninstall && s.view.focus == 0);
        press(KeyBack);
        assert(s.ui.focus == s.ui.uninstallItem());
        return 0;
    }
    if (!strcmp(mode, "layout-save")) {
        s.switchTheme(preview::Orbit);
        settle();
        press(KeyUp);
        press(KeySelect);
        press(KeySelect);
        assert(s.view.screen == Settings);
        press(KeyDown);
        press(KeySelect);
        assert(s.view.screen == Choice && s.view.focus == 1);
        press(KeyUp);
        press(KeySelect);
        assert(!nbt::ui::motion());
        press(KeyBack);
        press(KeyBack);
        assert(s.view.screen == Apps);
        assert(s.ui.appMenu.tap(s.ui, s.ui.appCount + 1, false));
        settle();
        assert(!s.view.appGrid);
        assert(s.ui.appMenu.tap(s.ui, 0, true));
        settle();
        press(KeyDown);
        press(KeySelect);
        assert(!s.ui.appMenu.picked() && !strcmp(s.view.items[0], "b"));
        return 0;
    }
    if (!strcmp(mode, "layout-restore")) {
        assert(s.view.orbit && !s.view.appGrid && !strcmp(s.view.items[0], "b"));
        assert(!motionAtStart);
        press(KeyUp);
        press(KeySelect);
        press(KeySelect);
        press(KeyDown);
        press(KeySelect);
        assert(s.view.screen == Choice && s.view.focus == 0);
        return 0;
    }
    if (!strcmp(mode, "save")) {
        s.switchTheme(preview::Orbit);
        settle();
        press(KeyUp);
        press(KeySelect);
        press(KeySelect);
        assert(s.view.screen == Settings);
        assert(s.view.itemCount == 4 && strstr(s.view.items[3], "Night vision"));
        const size_t row = 2; // Theme, Animations, Language, Night vision
        for (size_t i = 0; i < 3; ++i) {
            press(KeyDown);
        }
        press(KeySelect);
        assert(!strcmp(s.view.title, "Night vision") && s.view.itemCount == NightOptions::Count);
        for (size_t i = 0; i < NightOptions::Count; ++i) {
            assert(s.view.focus == i && s.view.items[i][0] && s.view.itemValue[i][0]);
            const std::string before = s.view.itemValue[i];
            press(KeySelect);
            assert(s.view.night.value[i] == 1 && before != s.view.itemValue[i]);
            press(KeyDown);
        }
        press(KeyBack);
        assert(s.view.focus == 3 && s.view.itemCount == 4);
        for (size_t i = 0; i < 3; ++i) {
            press(KeyUp);
        }
        for (size_t i = 0; i < row; ++i) {
            press(KeyDown);
        }
        press(KeySelect);
        assert(s.view.screen == LanguagePick);
        for (unsigned i = 0; i <= nbt::model::LangRu; ++i) {
            press(KeyDown);
        }
        press(KeySelect);
        assert(s.view.screen == Settings && s.ui.languageChoice == nbt::model::LangRu);
        for (size_t i = 0; i < row; ++i) {
            press(KeyUp);
        }
        press(KeySelect);
        assert(s.view.screen == Choice);
        press(KeyDown);
        press(KeySelect);
        assert(preview::design() == preview::Slate);
    } else if (!strcmp(mode, "menu")) {
        assert(preview::design() == preview::Slate && s.ui.languageChoice == nbt::model::LangRu);
        s.switchTheme(preview::Orbit);
    } else if (!strcmp(mode, "override")) {
        assert(preview::design() == preview::Slate && s.ui.languageChoice == nbt::model::LangFr);
    } else if (!strcmp(mode, "restore")) {
        assert(s.view.orbit && s.ui.languageChoice == nbt::model::LangRu);
        assert(!strcmp(s.view.items[s.view.appTiles + 1], "Список"));
        for (auto item : s.view.night.value) {
            assert(item == 1);
        }
        assert(s.view.night.seconds() == 30);
    } else {
        assert(!strcmp(mode, "invalid") && motionAtStart && preview::design() == preview::Apple &&
               s.ui.languageChoice == nbt::model::kLanguageAuto);
    }
    return 0;
}

static void checkDrive() {
    preview::DemoDrive drive;
    nbt::gui::UiView v = {};
    auto at = [&](uint64_t t) { drive.apply(v, 10000 + t); };
    auto key = [&](unsigned k) { assert(drive.key(k, true, false) && drive.key(k, false, false)); };
    at(0);
    assert(v.telemetry.simulated && v.telemetry.speed == 86 && v.telemetry.gear == 8);
    key('j');
    at(2500);
    assert(v.telemetry.hasSpeed);
    at(2501);
    assert(!v.telemetry.hasSpeed && v.telemetry.gear == 8);
    key('j');
    at(2502);
    assert(v.telemetry.hasSpeed && v.telemetry.gear == 8);
    at(5002);
    assert(v.telemetry.hasSpeed && !v.telemetry.gear);
    key('j');
    at(5003);
    assert(v.telemetry.hasSpeed && v.telemetry.gear == 8);
    key('x');
    at(5004);
    assert(!v.telemetry.hasSpeed && !v.telemetry.gear);
    key('x');
    key('v');
    auto trip = [&](unsigned ms, unsigned speed, unsigned gear, bool braking) {
        at(6000 + ms);
        assert(v.telemetry.hasSpeed && v.telemetry.speed == speed && v.telemetry.gear == gear);
        assert(v.brakeLight == braking && drive.rpm >= 750 && drive.rpm <= 7000);
    };
    trip(0, 0, 3, false);
    trip(6500, 42, 6, false);
    trip(11500, 84, 8, false);
    trip(17000, 42, 6, true);
    trip(20000, 0, 4, true);
    trip(22500, 6, 2, false);
    trip(25000, 0, 3, false);
    trip(26000, 0, 3, false);
    key('r');
    at(32100);
    key('k');
    at(32150);
    assert(v.brakeLight && v.telemetry.speed == 5 && v.telemetry.gear == 2);
    at(32475);
    assert(v.brakeLight && !v.telemetry.speed && v.telemetry.gear == 2);
    key('p');
    at(32500);
    assert(!v.brakeLight && v.telemetry.gear == 3 && drive.rpm == 750);
    key('v');
    drive.apply(v, 0);
    drive.apply(v, 6500);
    assert(v.telemetry.speed == 42 && v.telemetry.gear == 6);
    drive.apply(v, 1);
    assert(v.telemetry.gear == 3 && !v.telemetry.speed);
}

int main(int argc, char **argv) {
    if (argc == 3) {
        return checkDisplay(argv[1], argv[2]);
    }
    using namespace nbt::gui;
    assert(!preview::useHome());
    checkDock();
    checkDrive();
    const bool multiple = argc > 1;
    unsetenv("NBT_SIM_ROOT");
    unsetenv("MRH_STOCK");
    setenv("NBT_THEME", "apple", 1);
    setenv("NBT_SIM_APPS", multiple ? "a,b,c,d,e,f,g,h,i,j,k,l" : "a|Active,b,c,d,e", 1);
    auto session = std::make_shared<preview::Session>();
    auto &s = *session;
    assert(s.start());
    nbt::ui::set_motion(false);
    uint64_t now = 10000;
    auto draw = [&] {
        for (int i = 0; i < 5; ++i) {
            int result = s.tick(now);
            assert(result == 0 || result == 1);
            now += 10;
        }
    };
    draw();
    // The simulator reports Wi-Fi on its first PHONE STATUS response.
    // Stabilize it before comparing frames across a theme round trip.
    now += 2200;
    draw();
    assert(s.view.phoneLink == PhoneLinkWifi);
    const int scale = nbt::ui::draw::density();
    const int w = s.width, h = s.height;
    const int y = scale * (multiple ? 20 : 29), list = w - 78 * scale, settings = w - 39 * scale;
    const int count = multiple ? 12 : 5;
    assert(s.view.appGrid && s.view.appTiles == static_cast<size_t>(count));
    for (int number = 1; number < preview::Designs; ++number) {
        s.switchTheme(number);
        draw();
        assert(preview::design() == number && s.view.focus == 0);
        const auto initial = s.pixels;
        assert(s.view.orbit == (number == preview::Orbit));
        if (s.view.orbit) {
            assert(s.view.telemetry.simulated && s.view.telemetry.speed == 86 &&
                   s.view.telemetry.gear == 8);
            auto key = [&](unsigned k) {
                assert(s.drive.key(k, true, false));
                draw();
            };
            key('+');
            assert(s.view.telemetry.speed == 91 && initial != s.pixels);
            key('-');
            key('x');
            assert(!s.view.telemetry.hasSpeed && !s.view.telemetry.gear);
            key('x');
            for (unsigned i = 0; i < 11; ++i) {
                key('g');
                if (i == 3) {
                    assert(s.view.telemetry.hasSpeed && !s.view.telemetry.speed &&
                           s.view.telemetry.gear == 3);
                }
            }
            assert(initial == s.pixels);
            assert(UiRenderer::itemAt(423 * w / 720, 233 * h / 270) == 2);
            assert(UiRenderer::itemAt(484 * w / 720, 233 * h / 270) < 0);
            key('w');
            assert(s.view.weather.celsius == 21 && initial != s.pixels);
            key('w');
            assert(s.view.weather.celsius == 7);
            key('w');
            assert(s.view.weather.celsius == -6);
            key('w');
            assert(s.view.weather.kind == Weather::NoWeather && initial == s.pixels);
            // A tap on empty space restarts the timer. Neither animation nor
            // fresh speed samples count as input, even over the 2 min timeout.
            s.click(0, 0);
            draw();
            now += 9949;
            assert(s.tick(now) >= 0 && !s.view.orbitIdle);
            assert(s.tick(++now) == 1 && s.view.orbitIdle);
            const auto quiet = s.pixels;
            assert(initial != quiet && !s.view.orbitPhase);
            assert(UiRenderer::itemAt(311 * w / 720, 233 * h / 270) < 0);
            assert(UiRenderer::itemAt(693 * w / 720, 21 * h / 270) < 0);
            for (unsigned i = 0; i < 4; ++i) {
                key('w');
                assert(s.view.orbitIdle && quiet == s.pixels);
            }
            now += 121000;
            key('+');
            assert(s.view.orbitIdle && quiet != s.pixels && s.view.telemetry.speed == 91);
            key('-');
            assert(quiet == s.pixels);
            s.click(693 * w / 720, 21 * h / 270);
            s.ui.release(KeySelect);
            draw();
            assert(!s.view.orbitIdle && initial == s.pixels && s.ui.screen == Apps);
            nbt::ui::set_motion(true);
            now += 10000;
            draw();
            assert(s.view.orbitIdle && s.view.orbitPhase && quiet != s.pixels);
            const auto distance = s.view.orbitPhase;
            s.ui.press(KeySelect);
            s.ui.release(KeySelect);
            draw();
            assert(!s.view.orbitIdle && s.view.orbitPhase > distance && !s.view.focus);
            assert(s.ui.screen == Apps && !s.ui.holding && !s.view.dock[3]);
            key('x');
            uint32_t stopped = s.view.orbitPhase;
            draw();
            assert(s.view.orbitPhase == stopped);
            key('x');
            s.drive.speed = 0;
            draw();
            stopped = s.view.orbitPhase;
            s.ui.press(KeyDown);
            draw();
            assert(s.view.focus == 1 && s.view.orbitPhase == stopped && s.view.orbitPress);
            now += 170;
            draw();
            assert(s.view.orbitPhase == stopped && !s.view.orbitPress);
            s.ui.press(KeyUp);
            draw();
            now += 500;
            draw();
            assert(!s.view.focus && s.view.orbitPhase == stopped);
            s.drive.speed = 86;
            nbt::ui::set_motion(false);
            draw();
            assert(!s.view.orbitPhase && initial == s.pixels);
        }
        struct Targets {
            int x, y, listX, listY, gearX, gearY;
        };
        const Targets targets[] = {{219, 135, 655, 244, 692, 244}, {311, 233, 657, 21, 693, 21},
                                   {25, 27, 25, 218, 25, 252},     {25, 25, 25, 218, 25, 252},
                                   {25, 26, 25, 218, 25, 252},     {82, 235, 655, 62, 687, 62},
                                   {272, 246, 462, 246, 498, 246}};
        static_assert(sizeof(targets) / sizeof(*targets) == preview::Designs - 1, "Missing design");
        const auto &pos = targets[number - 1];
        const int row = pos.y * h / 270, toggleX = pos.listX * w / 720,
                  toggleY = pos.listY * h / 270;
        auto checkPage = [&](int start) {
            const int x = number == preview::Horizon && start == 10 ? 329 : pos.x;
            assert(UiRenderer::itemAt(x * w / 720, row) == start);
            bool found[5] = {};
            for (int y = 0; y < h; y += 8) {
                for (int col = 0; col < w; col += 8) {
                    int hit = UiRenderer::itemAt(col, y);
                    if (hit >= 0 && hit < count) {
                        assert(hit >= start && hit < start + 5);
                        found[hit - start] = true;
                    }
                }
            }
            for (int k = 0; k < 5 && start + k < count; ++k) {
                assert(found[k] == (number != preview::Orbit || k < 3));
            }
        };
        checkPage(0);
        if (number == preview::Horizon) {
            assert(UiRenderer::itemAt(115 * w / 720, 185 * h / 270) == 0);
        }
        assert(UiRenderer::itemAt(toggleX, toggleY) == count + 1);
        assert(UiRenderer::itemAt(pos.gearX * w / 720, pos.gearY * h / 270) == count);
        for (int i = 1; i <= (number == preview::Orbit ? 5 : count + 2); ++i) {
            s.ui.press(KeyDown);
            now += 34;
            assert(s.tick(now) == 1);
            assert(s.view.screen == Apps && !s.ui.wantsExit());
            if (i == 1) {
                assert(initial != s.pixels);
            }
            if (multiple && number != preview::Orbit && (i == 5 || i == 10)) {
                checkPage(i);
            }
        }
        draw();
        assert(s.view.focus == 0 && s.pixels == initial);
        s.toggleStyle();
        draw();
        assert(preview::design() == preview::Stock);
        s.toggleStyle();
        draw();
        assert(preview::design() == number && s.pixels == initial);
        s.click(toggleX, toggleY);
        s.ui.release(KeySelect);
        draw();
        assert(!s.view.appGrid);
        if (number == preview::Orbit) {
            assert(s.view.orbit && s.view.telemetry.simulated);
            nbt::ui::set_motion(true);
            draw();
            const uint32_t distance = s.view.orbitPhase;
            const auto still = s.pixels;
            now += 100;
            draw();
            assert(s.view.orbitPhase != distance && s.pixels != still);
            nbt::ui::set_motion(false);
            draw();
            assert(!s.view.orbitPhase);
            assert(UiRenderer::itemAt(w * 657 / 720, h * 21 / 270) == count + 1);
            assert(UiRenderer::itemAt(w * 693 / 720, h * 21 / 270) == count);
            for (int i = 0; i < count + 2; ++i) {
                s.ui.press(KeyDown);
                s.ui.release(KeyDown);
                draw();
                assert(s.view.screen == Apps && !s.view.appGrid);
                if (!multiple && s.view.focus == 0) {
                    // Same running dot, different worker status. The list must redraw.
                    assert(s.view.lineCount && strstr(s.view.lines[0], "Active"));
                    const auto active = s.pixels;
                    strcpy(s.ui.appStatus[0], "No signal");
                    draw();
                    assert(strstr(s.view.lines[0], "No signal") && s.pixels != active);
                    strcpy(s.ui.appStatus[0], "Active");
                    draw();
                    assert(s.pixels == active);
                }
                if (s.view.focus == 1) {
                    assert(s.view.lineCount == 0); // No shortcut instructions over the car.
                }
            }
            assert(s.view.focus == static_cast<size_t>(count + 1));
        }
        s.ui.press(KeySelect);
        s.ui.release(KeySelect);
        draw();
        assert(s.view.appGrid);
        s.ui.press(KeyDown);
        s.ui.press(KeyDown);
        draw();
        assert(s.view.focus == 0);
    }
    s.switchTheme(0);
    draw();
    assert(UiRenderer::itemAt(list, y) == count + 1);
    assert(UiRenderer::itemAt(settings, y) == count);
    assert(UiRenderer::itemAt(0, 0) < 0);
    for (int col = 0; col < 5; col++) {
        const int x = (2 * col + 1) * w / 10;
        assert(UiRenderer::itemAt(x, multiple ? h / 3 : h / 2) == col);
        if (multiple) {
            assert(UiRenderer::itemAt(x, h * 3 / 4) == col + 5);
        }
    }
    // Interrupt the animated cursor repeatedly while wrapping across both header buttons.
    nbt::ui::set_motion(true);
    for (Key key : {KeyDown, KeyUp}) {
        for (int step = 0; step < (count + 2) * 3; ++step) {
            s.ui.press(key);
            now += 33;
            assert(s.tick(now) == 1);
            assert(s.view.screen == Apps && !s.ui.wantsExit());
        }
        assert(s.view.focus == 0);
    }
    nbt::ui::set_motion(false);
    draw();
    assert(s.ui.appMenu.tap(s.ui, 0, true));
    draw();
    assert(s.view.appPicked);
    s.ui.press(KeyDown);
    draw();
    assert(s.view.focus == 1);
    s.ui.press(KeyBack);
    draw();
    assert(!s.view.appPicked && s.view.focus == 0);
    for (int i = 0; i < count; ++i) {
        s.ui.press(KeyDown);
        draw();
        if (multiple && i == 9) {
            assert(UiRenderer::itemAt(w / 10, h * 3 / 4) == 10);
            assert(UiRenderer::itemAt(9 * w / 10, h * 3 / 4) < 0);
        }
    }
    assert(s.view.focus == static_cast<size_t>(count + 1));
    s.ui.press(KeyDown);
    draw();
    assert(s.view.focus == static_cast<size_t>(count));
    s.click(list, y);
    s.ui.release(KeySelect);
    draw();
    assert(!s.view.appGrid);
    s.ui.press(KeySelect);
    s.ui.release(KeySelect);
    draw();
    assert(s.view.appGrid);
    s.click(settings, y);
    s.ui.release(KeySelect);
    draw();
    assert(s.view.screen == SettingsSections);
    auto click = [&](int x, int rowY) {
        s.click(x, rowY);
        s.ui.release(KeySelect);
        draw();
    };
    auto press = [&](Key key) {
        s.ui.press(key);
        s.ui.release(key);
        draw();
    };
    click(0, 0);
    assert(s.view.screen == SettingsSections);
    s.switchTheme(preview::Orbit);
    draw();
    assert(s.view.showsOrbitRoad() && s.view.telemetry.simulated);
    nbt::ui::set_motion(true);
    draw();
    const auto still = s.pixels;
    now += 100;
    draw();
    const uint32_t distance = s.view.orbitPhase;
    assert(distance && s.pixels != still);
    click(w * 350 / 720, h * 45 / 270);
    assert(s.view.screen == Settings);
    click(w * 390 / 720, h * 212 / 270);
    assert(!strcmp(s.view.title, "Night vision") && s.view.itemCount == NightOptions::Count);
    click(w * 390 / 720, h * 45 / 270);
    assert(s.view.night.seconds() == 30);
    press(KeySelect);
    assert(!s.view.night.seconds());
    press(KeySelect);
    assert(s.view.night.seconds() == 5);
    press(KeySelect);
    assert(s.view.night.seconds() == 10);
    click(w * 31 / 720, h * 25 / 270);
    assert(s.view.focus == 3);
    click(w * 390 / 720, h * 165 / 270);
    assert(s.view.screen == LanguagePick && s.view.orbitPhase >= distance);
    nbt::ui::set_motion(false);
    draw();
    assert(!s.view.orbitPhase);
    for (size_t i = 0; i < s.view.itemCount; ++i) {
        press(KeyDown);
    }
    assert(s.view.focus == s.view.itemCount - 1);
    click(w * 31 / 720, h * 25 / 270);
    assert(s.view.screen == Settings);
    click(w * 31 / 720, h * 25 / 270);
    assert(s.view.screen == SettingsSections);
    s.switchTheme(preview::Apple);
    draw();
    click(w / 6, h / 3);
    assert(s.view.screen == Settings && strstr(s.view.itemValue[0], "apple design"));
    click(w / 2, 88 * scale);
    assert(s.view.screen == Choice && strstr(s.view.items[0], "apple design"));
    assert(s.view.itemCount == 12);
    for (int i = 1; i <= 7; ++i) {
        assert(strstr(s.view.items[i], preview::name(static_cast<preview::Design>(i))));
        int x = s.view.orbit ? w * 2 / 3 : w * (1 + 2 * (i % 4)) / 8;
        int y = s.view.orbit ? h * (44 + 45 * i) / 270 : (99 + 63 * (i / 4)) * scale;
        assert(UiRenderer::itemAt(x, y) == i);
        click(x, y);
        assert(s.view.screen == Settings && preview::design() == i);
        press(KeySelect);
        assert(s.view.screen == Choice && s.view.focus == static_cast<size_t>(i));
    }
    press(KeyDown);
    press(KeyDown);
    press(KeySelect);
    assert(s.view.screen == Settings && !preview::useHome());
    press(KeySelect);
    assert(s.view.screen == Choice && s.view.focus == 9);
    for (int i = 0; i < 9; ++i) {
        press(KeyUp);
    }
    press(KeySelect);
    assert(s.view.screen == Settings && preview::design() == preview::Apple);
    click(w / 2, 171 * scale);
    assert(s.view.screen == LanguagePick);
    for (size_t step = 0; step < s.view.itemCount; ++step) {
        press(KeyDown);
    }
    assert(s.view.focus == s.view.itemCount - 1);
    click(31 * scale, 24 * scale);
    assert(s.view.screen == Settings);
    click(31 * scale, 24 * scale);
    assert(s.view.screen == SettingsSections);
    click(w * 5 / 6, h * 2 / 3);
    assert(s.view.screen == Settings && s.view.itemCount == 4);
    press(KeyBack);
    click(w / 2, h * 2 / 3);
    assert(s.view.screen == Shortcuts && s.view.itemCount == 3);
    press(KeySelect);
    assert(s.view.screen == ShortcutPick);
    press(KeyBack);
    press(KeyBack);
    click(w / 6, h * 2 / 3);
    press(KeySelect);
    assert(s.view.screen == PairMethod);
    press(KeySelect);
    assert(s.view.screen == Pairing);
    s.upload();
    now += 1100;
    draw();
    assert(s.view.screen == PhoneConfirm && s.ui.phoneUsb);
    printf("%dx%d, %d apps: OK\n", w, h, count);
}
