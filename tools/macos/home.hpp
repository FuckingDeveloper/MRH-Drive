// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "lvgl.h"
#include "nbt/ui/theme.hpp"

namespace preview {
bool useHome();
bool showHints();
bool wallpaper(lv_obj_t *screen, const nbt::ui::Palette &palette, int width, int height);
} // namespace preview
