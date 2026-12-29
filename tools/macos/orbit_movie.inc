// SPDX-License-Identifier: MPL-2.0
bool prepareDemo();

// Pipe the actual preview frames to an encoder. Never read a user's app folder.
static int movie(bool menus, bool idle, bool trip) {
    using namespace nbt::gui;
    unsetenv("NBT_SIM_APPS");
    setenv("NBT_LANGUAGE", "ru", 1);
    setenv("NBT_SIM_FRAME", "1280x480", 1);
    auto session = std::make_shared<preview::Session>();
    auto &s = *session;
    if (!prepareDemo() || !s.start() || s.width != 1280 || s.height != 480) {
        return 1;
    }
    nbt::ui::set_motion(false);
    uint64_t now = 10000;
    auto step = [&](uint64_t time) {
        int result = s.tick(time);
        CHECK(result == 0 || result == 1);
    };
    for (int i = 0; i < 10; ++i, now += 10) {
        step(now);
    }
    CHECK(s.view.appGrid && !s.view.focus && s.view.appTiles == 5);
    CHECK(!s.view.dock[3] && !s.view.dock[4]);
    nbt::ui::set_motion(true);
    // Exercise the same controls as the interactive preview. Start timing the
    // idle take at frame zero, after warming up the controller and artwork.
    s.ui.appMenu.wake();
    const struct Event {
        unsigned frame;
        Key key;
    } navigation[] = {{80, KeySelect},  {106, KeyDown},   {122, KeyDown},
                      {140, KeySelect}, {180, KeyBack},   {196, KeyBack},
                      {215, KeyDown},   {232, KeySelect}, {275, KeyBack}};
    const unsigned count = trip ? 780 : idle ? 450 : 300;
    for (unsigned i = 0; i < count; ++i) {
        if (trip) {
            if (i == 0) {
                s.drive.key('v', true, false);
            }
            if (i == 0 || i == 150 || i == 240) {
                s.drive.key('w', true, false);
            }
            if (i == 390 || i == 410 || i == 540) {
                const Key key = i == 540 ? KeyUp : KeyDown;
                s.ui.press(key);
                s.ui.release(key);
            }
        } else if (idle) {
            if (i == 405 || i == 430) {
                s.ui.press(KeyDown);
                s.ui.release(KeyDown);
            }
        } else if (menus ? (i == 0 || i == 36) : (i == 45 || i == 109 || i == 150 || i == 212)) {
            s.click((menus && i ? 693 : 657) * s.width / 720, 21 * s.height / 270);
            s.ui.release(KeySelect);
        } else if (menus) {
            for (const auto &event : navigation) {
                if (event.frame == i) {
                    s.ui.press(event.key);
                    s.ui.release(event.key);
                }
            }
        } else if (i == 96 || i == 195) {
            s.ui.press(KeySelect);
            s.ui.release(KeySelect);
        } else if (i == 21) {
            s.ui.press(KeyDown);
        } else if (i == 80 || i == 115 || i == 171 || i == 180 || i == 219 || i == 231 ||
                   i == 254 || i == 272) {
            s.ui.press(KeyUp);
        }
        step(now + i * 1000 / 30);
        if (trip) {
            CHECK(s.view.telemetry.simulated && s.view.appGrid);
            CHECK(s.view.orbitIdle == (i >= 300 && i < 390));
            CHECK(i != 390 || !s.view.focus);
            CHECK(i != 420 || s.view.brakeLight);
            CHECK(i != 675 || s.view.telemetry.gear == 2);
        } else if (idle) {
            CHECK(s.view.orbitIdle == (i >= 300 && i < 405));
            CHECK(s.view.focus == (i < 430 ? 0u : 1u));
        } else if (menus) {
            CHECK(!i || (s.view.showsOrbitRoad() && s.view.orbitPhase));
            CHECK(i != 160 || s.view.screen == LanguagePick);
        } else if (i == 72 || i == 168) {
            CHECK(!s.view.appGrid && s.view.showsOrbitRoad() && s.view.orbitPhase);
        } else if (i == 130) {
            CHECK(s.view.appGrid && s.view.dock[3] == 5 && !s.view.dock[4]);
        }
        if (std::fwrite(s.pixels.data(), 1, s.pixels.size(), stdout) != s.pixels.size()) {
            return 1;
        }
    }
    CHECK((idle || trip) ? s.view.appGrid
          : menus        ? s.view.screen == SettingsSections
                         : s.view.screen == Apps && s.view.appGrid && s.view.dock[3] == 4 &&
                        s.view.dock[4] == 5);
    return std::fflush(stdout) == 0 ? 0 : 1;
}
