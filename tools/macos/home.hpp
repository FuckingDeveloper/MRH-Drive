// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "lvgl.h"
#include "nbt/gui/ui_view.hpp"
#include "nbt/ui/theme.hpp"
#include "themes.hpp"

namespace preview {
bool useHome();
const lv_image_dsc_t *thumbnail(int index, int width, int height);

const nbt::gui::UiView &currentView();
bool hasBack();
bool backHit(int x, int y);
bool showHints();
bool wallpaper(lv_obj_t *screen, const nbt::ui::Palette &palette, int width, int height);
} // namespace preview
