// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "page_state.hpp"
namespace nbt {
namespace ui {
namespace page {
int dashboard(PageRenderer::State &s, lv_obj_t *screen, int width, int height);
bool drawIcon(lv_obj_t *parent, const lv_image_dsc_t *icon, int x, int y, int side);
bool launcherHeader(PageRenderer::State &s, lv_obj_t *screen, int w, int h, int margin, int y,
                    bool hints);
bool themeSample(lv_obj_t *parent, size_t index, int x, int y, int width, int height);
int swatches(PageRenderer::State &s, lv_obj_t *parent, int left, int top, int width, int height);
int sections(PageRenderer::State &s, lv_obj_t *parent, int left, int y, int width, int height);
bool glass(lv_obj_t *parent, int x, int y, int w, int h, int radius, uint32_t color, lv_opa_t fill,
           bool focus);
} // namespace page
} // namespace ui
} // namespace nbt
