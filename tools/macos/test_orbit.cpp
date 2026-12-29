// SPDX-License-Identifier: MPL-2.0
// Write raw frames, including byte four. Compare both builds at identical inputs.
#include "nbt/gui/ui_renderer.hpp"
#include "nbt/ui/motion.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#ifdef NBT_MACOS_PREVIEW
#include "session.hpp"
#include <cstdlib>
#include <memory>
#endif

int main() {
    using namespace nbt::gui;
#ifdef NBT_MACOS_PREVIEW
    unsetenv("MRH_STOCK");
    unsetenv("NBT_LANGUAGE");
    unsetenv("NBT_SIM_FRAME");
    unsetenv("NBT_SIM_ROOT");
    setenv("NBT_THEME", "orbit", 1);
    setenv("NBT_SIM_APPS", "maps,music", 1);
    auto session = std::make_shared<preview::Session>();
    assert(session->start() && session->tick(10000) == 1 && session->view.orbit);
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
        for (size_t i = 0; i < v.itemCount; ++i) {
            v.focus = i;
            v.orbitPhase = static_cast<unsigned char>(i * 14);
            v.telemetry = i == 8 ? Telemetry()
                                 : Telemetry{static_cast<unsigned>(i * 32),
                                             static_cast<unsigned>(i + 3), true, false};
            v.phoneLink = i == 1 ? PhoneLinkWifi : PhoneLinkUnknown;
            v.appPicked = i == 2;
            assert(renderer.render(v, NULL, frame).ok());
            assert(UiRenderer::itemAt(int(657 * w / 720), int(21 * h / 270)) == 8);
            assert(std::fwrite(data.data(), 1, data.size(), stdout) == data.size());
        }
        UiView menu = v;
        auto capture = [&] {
            assert(renderer.render(menu, NULL, frame).ok());
            assert(std::fwrite(data.data(), 1, data.size(), stdout) == data.size());
        };
        auto hit = [&](size_t x, size_t y) {
            return UiRenderer::itemAt(int(x * w / 720), int(y * h / 270));
        };
        menu.appGrid = false;
        menu.focus = 0;
        capture();
        assert(hit(657, 21) == 8 && hit(693, 21) == 7 && hit(355, 68) == 0);
        menu.focus = 6;
        capture();
        assert(hit(355, 225) == 6);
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
            capture();
            assert(hit(350 + 210 * (i % 2), 35 + 67 * (i / 2)) == static_cast<int>(i));
            assert(UiRenderer::backAt(int(31 * w / 720), int(25 * h / 270)));
        }
        menu.screen = Settings;
        menu.itemCount = 2;
        menu.focus = 1;
        std::strcpy(menu.title, "Display");
        std::strcpy(menu.items[0], "Theme: MRH Drive");
        std::strcpy(menu.items[1], "Language: English");
        capture();
        assert(hit(430, 105) == 0 && hit(430, 165) == 1);
        menu.modal.shown = 1;
        menu.modal.itemCount = 1;
        std::strcpy(menu.modal.title, "Settings");
        std::strcpy(menu.modal.text, "Saved");
        std::strcpy(menu.modal.items[0], "OK");
        capture();
        assert(!UiRenderer::backAt(int(31 * w / 720), int(25 * h / 270)));
    }
    return std::fflush(stdout) == 0 ? 0 : 1;
}
