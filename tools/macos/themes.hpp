// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/ui/theme.hpp"
namespace preview {
enum Design { Stock = -1, Apple, Aurum, Orbit, Slate, Mint, Nimbus, Vector84, Horizon, Designs };
Design design();
Design lookup(const char *code);
const char *name(Design d);
const char *code(Design d);
void choose(Design d);
const nbt::ui::Palette &colors(Design d);
void landscape(uint32_t *pixels, int width, int height, Design d);
const uint32_t *background(const nbt::ui::Palette &c, int width, int height);
const char *clockText();
const char *calendarText();
} // namespace preview
