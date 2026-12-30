// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "embedded.hpp"
#include "navigation_demo.hpp"
#include "nbt/gui/frame.hpp"
#include "nbt/gui/ui_controller.hpp"
#include "telemetry_demo.hpp"
#include <string>
#include <vector>

namespace preview {
// Only enabled by the interactive demo. Each choice has an independent file.
struct DisplaySettings {
    std::string directory;
    enum Key { Theme, Language, Motion };
    std::string read(Key key) const;
    bool save(Key key, const char *code) const;
};

// The controller and both views are large. Allocate the session off the stack.
struct Session {
    std::shared_ptr<Embedded> guest;
    bool inside() const {
        return guest && guest->visible;
    }
    nbt::gui::UiController ui;
    nbt::gui::UiView view{};
    nbt::gui::UiView shown{};
    std::vector<unsigned char> pixels;
    int width = 1440;
    int height = 540;
    DemoDrive drive;
    NavigationDemo navigation;
    nbt::gui::Telemetry instruments = {};
    bool dirty = true;
    bool liveClock = false;
    int lastDesign = 0;
    void switchTheme(int index);
    char comparison[13] = "bmw";

    DisplaySettings display;
    bool start();
    void restore(const char *root);
    int tick(uint64_t now = 0); // -1 error, 0 unchanged, 1 redraw, 2 exit
    void click(int x, int y);
    void upload();
    void toggleStyle();
    void applyStyle(uint64_t now);
};
} // namespace preview
