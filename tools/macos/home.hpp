// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "lvgl.h"
#include "nbt/gui/ui_view.hpp"
#include "nbt/ui/theme.hpp"

namespace preview {
bool useHome();
void chooseApple(bool enabled);
const nbt::gui::UiView &currentView();
bool hasBack();
bool backHit(int x, int y);
bool showHints();
bool wallpaper(lv_obj_t *screen, const nbt::ui::Palette &palette, int width, int height);
} // namespace preview
