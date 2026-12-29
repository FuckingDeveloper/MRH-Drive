// SPDX-License-Identifier: MPL-2.0
#include "themes.hpp"
#include <cstring>

namespace preview {
namespace {
struct Theme {
    const char *code, *name;
    uint32_t bg, panel, selected, accent, secondary, mute;
    int radius;
};
// The live apple design palette is loaded separately from drive.json.
const Theme themes[] = {
    {"apple", "apple design", 0x0b1020, 0x192338, 0x276acd, 0x4bd6ff, 0x070821, 0xa1b3c9, 10},
    {"aurum", "Aurum", 0x120e0a, 0x211c17, 0x64401e, 0xffcb82, 0x070605, 0xc0ad94, 16},
    {"orbit", "Night vision", 0x100f1c, 0x242239, 0x753741, 0xff9078, 0x080916, 0xc8bdd5, 9},
    {"slate", "Slate", 0x212329, 0x33353c, 0x484c5d, 0xf2d9c7, 0x101115, 0xc1c4cf, 6},
    {"mint", "Mint", 0x030605, 0x191c1b, 0x205851, 0xb7f3e8, 0x000000, 0xafc5c1, 13},
    {"nimbus", "Nimbus", 0x222836, 0x191d29, 0x42546d, 0xc1dfff, 0x0a0c14, 0xc0cddb, 17},
    {"vector84", "Vector 84", 0x151109, 0x221706, 0x64320c, 0xffac37, 0x070808, 0xf1ba6d, 1},
    {"horizon", "BMW Horizon", 0x050b1b, 0x0b162c, 0x0c418c, 0x61caff, 0x040613, 0xb4caed, 2}};
static_assert(sizeof(themes) / sizeof(themes[0]) == Designs, "Missing design");
} // namespace
const char *name(Design d) {
    return d >= Apple && d < Designs ? themes[d].name : nullptr;
}
const char *code(Design d) {
    return d >= Apple && d < Designs ? themes[d].code : nullptr;
}
Design lookup(const char *value) {
    if (value && !strcmp(value, "MRH Drive")) { // Legacy NBT_THEME display name
        return Orbit;
    }
    for (int i = 0; value && i < Designs; ++i) {
        if (!strcmp(value, themes[i].code) || !strcmp(value, themes[i].name)) {
            return static_cast<Design>(i);
        }
    }
    return Stock;
}
const nbt::ui::Palette &colors(Design d) {
    static nbt::ui::Palette palettes[Designs];
    auto &c = palettes[d];
    if (!c.accent) {
        const auto &t = themes[d];
        c.background = t.bg;
        c.foreground = d == Vector84 ? 0xffdb94 : 0xf8f8fb;
        c.muted = t.mute;
        c.highlight = t.selected;
        c.highlight_fade = t.panel;
        c.track = t.selected;
        c.action = 0xff967a;
        c.action_highlight = 0x9e2f26;
        c.dialog = t.panel;
        c.accent = t.accent;
        c.rule = t.accent;
        c.radius = t.radius;
        c.panel = t.panel;
        c.deep = t.secondary;
    }
    return c;
}
} // namespace preview
