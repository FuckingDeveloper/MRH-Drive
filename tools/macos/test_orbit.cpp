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
            v.telemetry = i == 8 ? Telemetry()
                                 : Telemetry{static_cast<unsigned>(i * 32),
                                             static_cast<unsigned>(i + 3), true, false};
            v.phoneLink = i == 1 ? PhoneLinkWifi : PhoneLinkUnknown;
            v.appPicked = i == 2;
            assert(renderer.render(v, NULL, frame).ok());
            assert(UiRenderer::itemAt(int(657 * w / 720), int(21 * h / 270)) == 8);
            assert(std::fwrite(data.data(), 1, data.size(), stdout) == data.size());
        }
    }
    return std::fflush(stdout) == 0 ? 0 : 1;
}
