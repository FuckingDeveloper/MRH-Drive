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

#include "orbit_movie.inc"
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
    if (argc == 2 && (!strcmp(argv[1], "--demo") || !strcmp(argv[1], "--demo-menus") ||
                      !strcmp(argv[1], "--demo-idle") || !strcmp(argv[1], "--demo-drive"))) {
        return movie(!strcmp(argv[1], "--demo-menus"), !strcmp(argv[1], "--demo-idle"),
                     !strcmp(argv[1], "--demo-drive"));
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
        auto hit = [&](size_t x, size_t y) {
            return UiRenderer::itemAt(int(x * w / 720), int(y * h / 270));
        };
        for (size_t i = 0; i < v.itemCount; ++i) {
            v.dock[3] = i >= 1 ? 4 : 0;
            v.dock[4] = i >= 2 ? 5 : 0;
            v.focus = i;
            v.orbitPhase = static_cast<uint32_t>(i * 2901);
            v.telemetry = i == 8 ? Telemetry()
                                 : Telemetry{static_cast<unsigned>(i * 32),
                                             static_cast<unsigned>(i + 3), true, false};
            v.phoneLink = i == 1 ? PhoneLinkWifi : PhoneLinkUnknown;
            v.appPicked = i == 2;
            capture(v);
            CHECK(hit(657, 21) == 8 && hit(693, 21) == 7);
            CHECK(hit(40, 110) < 0 && hit(40, 233) < 0);
            CHECK(hit(40, 22) < 0 && hit(160, 22) < 0);
            CHECK(hit(525, 233) < 0);
            CHECK(hit(670, 223) == (i < v.appTiles ? int(i) : -1));
            CHECK(hit(670, 243) == (i < v.appTiles ? int(i) : -1));
            if (!i) {
                CHECK(hit(540, 233) < 0 && hit(610, 223) == 0);
                // Simulated readings are marked in the Mac window, outside the shared frame.
                const auto connected = data;
                v.telemetry.simulated = true;
                UiRenderer::invalidate();
                CHECK(renderer.render(v, NULL, frame).ok() && data == connected);
                v.telemetry.simulated = false;
                CHECK(hit(311, 233) == 0 && hit(367, 233) == 1 && hit(423, 233) == 2);
                CHECK(hit(250, 233) < 0 && hit(484, 233) < 0);
            } else if (i == 1) {
                CHECK(hit(278, 233) == 0 && hit(456, 233) == 3 && hit(495, 233) < 0);
            } else {
                CHECK(hit(250, 233) == 0 && hit(428, 233) == 3 && hit(484, 233) == 4);
            }
        }
        UiView sky = v;
        sky.orbitPhase = 0;
        sky.weather = Weather{Weather::Clear, 21, 0};
        capture(sky);
        const auto sunny = data;
        sky.weather = Weather{Weather::Rain, 7, 80};
        capture(sky);
        CHECK(data != sunny);
        const auto rain = data;
        sky.brakeLight = true;
        capture(sky);
        CHECK(data != rain);
        UiView idle = v;
        idle.orbitIdle = true;
        idle.phoneLink = PhoneLinkWifi;
        capture(idle);
        CHECK(hit(657, 21) < 0 && hit(693, 21) < 0 && hit(367, 233) < 0);
        const auto clean = data;
        idle.focus = 0;
        idle.phoneLink = PhoneLinkNone;
        idle.dock[3] = idle.dock[4] = 0;
        CHECK(renderer.render(idle, NULL, frame).ok() && data == clean);
        idle.telemetry = Telemetry{86, 8, true, false};
        capture(idle);
        CHECK(data != clean && hit(671, 235) < 0);
        // A free pin still opens the list. An empty recent is not interactive.
        UiView menu = v;
        menu.dock[1] = menu.dock[3] = menu.dock[4] = 0;
        CHECK(renderer.render(menu, NULL, frame).ok());
        CHECK(hit(367, 233) == 8 && hit(484, 233) < 0);
        menu = v;
        nbt::ui::set_motion(true);
        menu.focus = 0;
        UiRenderer::prepare(menu, 10);
        menu.orbitIdle = true;
        UiRenderer::prepare(menu, 100);
        UiRenderer::prepare(menu, 280);
        CHECK(menu.orbitFade == 128);
        capture(menu);
        CHECK(hit(693, 21) < 0);
        const auto half = data;
        menu.orbitIdle = false; // Wake halfway through. No flash or stale hit areas.
        UiRenderer::prepare(menu, 280);
        CHECK(menu.orbitFade == 128);
        CHECK(renderer.render(menu, NULL, frame).ok() && data == half);
        CHECK(hit(693, 21) == 7);
        UiRenderer::prepare(menu, 370);
        CHECK(menu.orbitFade == 64);
        capture(menu);
        CHECK(data != half);
        UiRenderer::prepare(menu, 460);
        CHECK(!menu.orbitFade);
        menu.orbitIdle = true;
        menu.night.value[NightOptions::Transitions] = 1;
        UiRenderer::prepare(menu, 480);
        CHECK(!menu.orbitFade);
        menu.orbitIdle = false;
        menu.night.value[NightOptions::Transitions] = 0;
        nbt::ui::set_motion(false);
        UiRenderer::prepare(menu, 500);
        nbt::ui::set_motion(true);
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
        for (unsigned t : {1033u, 1250u, 1320u, 1550u}) {
            if (t == 1320) {
                menu.focus = 2;
            }
            UiRenderer::prepare(menu, t);
            CHECK(menu.orbitPhase);
            capture(menu);
        }
        const uint32_t travel = menu.orbitPhase;
        menu.appGrid = false;
        menu.focus = 0;
        menu.telemetry = Telemetry{0, 3, true, false};
        UiRenderer::prepare(menu, 1550);
        UiRenderer::prepare(menu, 1650);
        CHECK(menu.orbitFade && menu.orbitFade < 186);
        capture(menu);
        UiRenderer::prepare(menu, 1850);
        CHECK(!menu.orbitFade);
        menu.telemetry = Telemetry{36, 5, true, false};
        CHECK(menu.orbitPhase == travel);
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
        // The list advances the same odometer. It must move the car without
        // repainting any rows, and stop on stale data or a stationary car.
        UiRenderer::prepare(menu, 1950);
        CHECK(menu.orbitPhase == travel + 4096u);
        Area dirty = {};
        CHECK(renderer.render(menu, NULL, frame, &dirty).ok() && data != list);
        CHECK(dirty.width && dirty.x + dirty.width < w * 2 / 5);
        // The rear lights are above the moving asphalt, inside the body mask.
        bool carMoved = false;
        for (size_t y = 110 * h / 270; y < 122 * h / 270; ++y) {
            const size_t start = (y * w + 76 * w / 720) * 4;
            if (std::memcmp(data.data() + start, list.data() + start, 62 * w / 720 * 4)) {
                carMoved = true;
                break;
            }
        }
        CHECK(carMoved);
        const auto moving = data;
        menu.telemetry = Telemetry();
        UiRenderer::prepare(menu, 2050);
        CHECK(menu.orbitPhase == travel + 4096u);
        CHECK(renderer.render(menu, NULL, frame).ok() && data == moving);
        menu.telemetry = Telemetry{0, 3, true, false};
        UiRenderer::prepare(menu, 2150);
        CHECK(menu.orbitPhase == travel + 4096u);
        menu.telemetry = Telemetry{36, 2, true, false};
        UiRenderer::prepare(menu, 2250);
        CHECK(menu.orbitPhase == travel);
        CHECK(renderer.render(menu, NULL, frame).ok() && data == list);
        menu.appGrid = true;
        UiRenderer::prepare(menu, 2250);
        CHECK(menu.orbitPhase == travel);
        menu.appGrid = false;
        nbt::ui::set_motion(false);
        UiRenderer::prepare(menu, 2350);
        CHECK(!menu.orbitPhase);
        menu.focus = 6;
        capture(menu);
        CHECK(hit(355, 225) == 6);
        nbt::ui::set_motion(true);
        menu.telemetry = Telemetry{36, 5, true, false};
        UiRenderer::prepare(menu, 2400);
        UiRenderer::prepare(menu, 2500);
        CHECK(menu.orbitPhase == 4096);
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
            UiRenderer::prepare(menu, 2600 + 100 * i);
            CHECK(menu.orbitPhase == (i + 2) * 4096);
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
        UiRenderer::prepare(menu, 3300);
        CHECK(menu.orbitPhase == 9 * 4096);
        capture(menu);
        CHECK(hit(430, 105) == 0 && hit(430, 165) == 1);
        menu.modal.shown = 1;
        menu.modal.itemCount = 1;
        std::strcpy(menu.modal.title, "Settings");
        std::strcpy(menu.modal.text, "Saved");
        std::strcpy(menu.modal.items[0], "OK");
        UiRenderer::prepare(menu, 3400);
        CHECK(menu.orbitPhase == 9 * 4096);
        capture(menu);
        nbt::ui::set_motion(false);
        CHECK(!UiRenderer::backAt(int(31 * w / 720), int(25 * h / 270)));
        CHECK(frames == 32);
    }
    return std::fflush(stdout) == 0 ? 0 : 1;
}
