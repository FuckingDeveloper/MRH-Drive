// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/ui_view.hpp"
#include "nbt/ui/renderer.hpp"
namespace nbt {
namespace gui {
const lv_image_dsc_t *planetImage(const lv_image_dsc_t &scene, const lv_area_t &area,
                                  unsigned tone);
void orbitPage(const UiView &view, ui::Page &page, ui::Custom &custom);
void orbitMenu(const UiView &view, ui::Page &page, ui::Custom &custom);
void orbitDialog(ui::PageRenderer::State &state);
const lv_image_dsc_t *orbitTexture(unsigned width, unsigned height, bool menu = false);
} // namespace gui
} // namespace nbt
