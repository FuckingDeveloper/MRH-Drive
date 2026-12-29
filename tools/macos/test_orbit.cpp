// SPDX-License-Identifier: MPL-2.0
// Write raw frames, including byte four. Compare both builds at identical inputs.
#include "nbt/gui/ui_renderer.hpp"
#include "nbt/ui/motion.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// These checks include rendering and I/O. They must run even with NDEBUG.
#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                   \
            std::exit(EXIT_FAILURE);                                                               \
        }                                                                                          \
    } while (0)

#ifdef NBT_MACOS_PREVIEW
#include "session.hpp"
#include <memory>

bool prepareDemo();

// Pipe the actual preview frames to an encoder. Never read a user's app folder.
static int movie() {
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
    auto key = [&](char c) {
        if (c == 'e') {
            s.ui.press(KeySelect);
            s.ui.release(KeySelect);
        } else if (c == 'a' || c == 'd') {
            s.ui.press(c == 'a' ? KeyUp : KeyDown);
        }
    };
    for (const char *p = " aaeaeaaaaeaaedd"; *p; ++p) {
        key(*p);
        for (int i = 0; i < 10; ++i, now += 10) {
            step(now);
        }
    }
    CHECK(s.view.appGrid && !s.view.focus && s.view.appTiles == 5);
    nbt::ui::set_motion(true);
    for (unsigned i = 0; i < 300; ++i) {
        if (i == 52 || i == 98 || i == 144 || i == 186 || i == 222 || i == 261 || i == 279) {
            key('d');
        }
        if (i == 239) {
            key('e');
        }
        step(now + i * 1000 / 30);
        if (std::fwrite(s.pixels.data(), 1, s.pixels.size(), stdout) != s.pixels.size()) {
            return 1;
        }
    }
    CHECK(s.view.screen == Apps && s.view.appViewSelector && !s.view.appGrid);
    return std::fflush(stdout) == 0 ? 0 : 1;
}
#endif

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    using namespace nbt::gui;
#ifdef NBT_MACOS_PREVIEW
    unsetenv("MRH_STOCK");
    unsetenv("NBT_LANGUAGE");
    unsetenv("NBT_SIM_FRAME");
    unsetenv("NBT_SIM_ROOT");
    setenv("NBT_THEME", "orbit", 1);
    if (argc == 2 && !strcmp(argv[1], "--demo")) {
        return movie();
    }
    setenv("NBT_SIM_APPS", "maps,music", 1);
    auto session = std::make_shared<preview::Session>();
    CHECK(session->start() && session->tick(10000) == 1 && session->view.orbit);
#endif
    nbt::ui::set_motion(false);
    UiRenderer renderer;
    UiView v = {};
    v.screen = Apps;
    v.orbit = v.appViewSelector = v.appGrid = true;
    v.progress = v.modal.progress = v.stepProgress = -1;
    v.appTiles = 7;
    for (unsigned char i = 0; i < 5; ++i) {
        v.dock[i] = i + 1;
    }
    v.itemCount = 9;
    v.appActive[0] = true;
    v.lineCount = 1;
    std::strcpy(v.lines[0], "Connected");
    std::strcpy(v.appControls, "Options");
    const char *names[] = {"Android Auto", "Music", "Maps",     "Radio", "Tools",
                           "Navigation",   "Phone", "Settings", "List"};
    for (size_t i = 0; i < v.itemCount; ++i) {
        std::strcpy(v.items[i], names[i]);
    }
    for (size_t w : {720u, 1280u, 1440u}) {
        size_t h = w * 3 / 8;
        std::vector<unsigned char> data(w * h * 4);
        Frame frame = {data.data(), data.size(), w, h, w * 4};
        UiRenderer::invalidate();
        size_t frames = 0;
        auto capture = [&](UiView &view) {
            CHECK(renderer.render(view, NULL, frame).ok());
            CHECK(std::fwrite(data.data(), 1, data.size(), stdout) == data.size());
            ++frames;
        };
        for (size_t i = 0; i < v.itemCount; ++i) {
            v.focus = i;
            v.orbitPhase = static_cast<uint32_t>(i * 2901);
            v.telemetry = i == 8 ? Telemetry()
                                 : Telemetry{static_cast<unsigned>(i * 32),
                                             static_cast<unsigned>(i + 3), true, false};
            v.phoneLink = i == 1 ? PhoneLinkWifi : PhoneLinkUnknown;
            v.appPicked = i == 2;
            capture(v);
            CHECK(UiRenderer::itemAt(int(657 * w / 720), int(21 * h / 270)) == 8);
        }
        UiView menu = v;
        auto hit = [&](size_t x, size_t y) {
            return UiRenderer::itemAt(int(x * w / 720), int(y * h / 270));
        };
        nbt::ui::set_motion(true);
        menu.focus = 0;
        // A tenth of a second at 36 km/h advances exactly one metre.
        // Reverse must undo the same step, even across the unsigned wrap.
        menu.telemetry = Telemetry{36, 2, true, false};
        UiRenderer::prepare(menu, 700);
        UiRenderer::prepare(menu, 800);
        CHECK(menu.orbitPhase == 0u - 4096u);
        menu.telemetry.gear = 5;
        UiRenderer::prepare(menu, 900);
        CHECK(menu.orbitPhase == 0);
        menu.telemetry = Telemetry{86, 8, true, false};
        UiRenderer::prepare(menu, 1000);
        menu.focus = 1;
        for (unsigned t : {1033u, 1250u, 1320u, 1850u}) {
            if (t == 1320) {
                menu.focus = 2;
            }
            UiRenderer::prepare(menu, t);
            CHECK(menu.orbitPhase && (menu.planet.arc != 0) == (t < 1850));
            capture(menu);
        }
        nbt::ui::set_motion(false);
        menu.appGrid = false;
        UiRenderer::prepare(menu, 1900);
        CHECK(!menu.orbitPhase && !menu.planet.arc);
        menu.focus = 0;
        capture(menu);
        CHECK(hit(657, 21) == 8 && hit(693, 21) == 7 && hit(355, 68) == 0);
        CHECK(hit(657, 43) < 0 && hit(693, 43) < 0);
        // The controller help is hidden, but a status change must reach the panel.
        const auto list = data;
        std::strcpy(menu.appControls, "OPTION to configure");
        CHECK(renderer.render(menu, NULL, frame).ok() && data == list);
        std::strcpy(menu.lines[0], "No signal");
        CHECK(renderer.render(menu, NULL, frame).ok() && data != list);
        std::strcpy(menu.lines[0], "Connected");
        CHECK(renderer.render(menu, NULL, frame).ok() && data == list);
        menu.focus = 6;
        capture(menu);
        CHECK(hit(355, 225) == 6);
        menu.screen = SettingsSections;
        menu.appViewSelector = false;
        menu.appTiles = 0;
        menu.itemCount = 7;
        menu.lineCount = 0;
        std::strcpy(menu.title, "Settings");
        const char *sections[] = {"Display",       "Controller",  "Sound",           "Pairing",
                                  "App shortcuts", "Maintenance", "Reset apps order"};
        for (size_t i = 0; i < 7; ++i) {
            std::strcpy(menu.items[i], sections[i]);
        }
        for (size_t i = 0; i < 7; ++i) {
            menu.focus = i;
            capture(menu);
            CHECK(hit(350 + 210 * (i % 2), 35 + 67 * (i / 2)) == static_cast<int>(i));
            CHECK(UiRenderer::backAt(int(31 * w / 720), int(25 * h / 270)));
        }
        menu.screen = Settings;
        menu.itemCount = 2;
        menu.focus = 1;
        std::strcpy(menu.title, "Display");
        std::strcpy(menu.items[0], "Theme: Night vision");
        std::strcpy(menu.items[1], "Language: English");
        capture(menu);
        CHECK(hit(430, 105) == 0 && hit(430, 165) == 1);
        menu.modal.shown = 1;
        menu.modal.itemCount = 1;
        std::strcpy(menu.modal.title, "Settings");
        std::strcpy(menu.modal.text, "Saved");
        std::strcpy(menu.modal.items[0], "OK");
        capture(menu);
        CHECK(!UiRenderer::backAt(int(31 * w / 720), int(25 * h / 270)));
        CHECK(frames == 24);
    }
    return std::fflush(stdout) == 0 ? 0 : 1;
}
