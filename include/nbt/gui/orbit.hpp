// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/ui_view.hpp"
#include "nbt/ui/renderer.hpp"
namespace nbt {
namespace gui {
void orbitPage(const UiView &view, ui::Page &page, ui::Custom &custom);
const lv_image_dsc_t *orbitTexture(unsigned width, unsigned height);
} // namespace gui
} // namespace nbt
