// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/ui_view.hpp"
#include "nbt/ui/renderer.hpp"
namespace nbt {
namespace gui {
bool drawRoad(lv_obj_t *screen, const lv_image_dsc_t &scene, const lv_area_t &region,
              const UiView &view);
bool fadeOrbitControls(lv_obj_t *screen, const lv_image_dsc_t &scene, unsigned char opacity);
void animateDrive(UiView &view, uint64_t now);
void orbitPage(const UiView &view, ui::Page &page, ui::Custom &custom);
void orbitMenu(const UiView &view, ui::Page &page, ui::Custom &custom);
void orbitDialog(ui::PageRenderer::State &state);
enum OrbitArt { HomeArt, MenuArt, ListArt, IdleArt };
const lv_image_dsc_t *orbitTexture(unsigned width, unsigned height, OrbitArt art = HomeArt,
                                   unsigned recent = 0);
} // namespace gui
} // namespace nbt
