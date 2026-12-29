// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/ui_view.hpp"
#include "nbt/ui/renderer.hpp"
namespace nbt {
namespace gui {
const lv_image_dsc_t *planetImage(const lv_image_dsc_t &scene, const lv_area_t &area, unsigned tone,
                                  const UiView::Planet &pose);
const lv_image_dsc_t *roadImage(const lv_image_dsc_t &scene, const lv_area_t &area,
                                uint32_t travel);
void animateDrive(UiView &view, uint64_t now);
unsigned orbitTone(const UiView &view);
void orbitPage(const UiView &view, ui::Page &page, ui::Custom &custom);
void orbitMenu(const UiView &view, ui::Page &page, ui::Custom &custom);
void orbitDialog(ui::PageRenderer::State &state);
enum OrbitArt { HomeArt, MenuArt, ListArt };
const lv_image_dsc_t *orbitTexture(unsigned width, unsigned height, OrbitArt art = HomeArt);
} // namespace gui
} // namespace nbt
