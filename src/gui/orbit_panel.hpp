// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/app_icons.hpp"
#include "nbt/gui/orbit.hpp"
#include "nbt/gui/section_paths.hpp"
#include "nbt/gui/text.hpp"
#include "page_state.hpp"
#ifdef NBT_MACOS_PREVIEW
#include "menus.hpp"
#endif
#include <stdio.h>
#include <string.h>

namespace nbt {
namespace gui {
namespace orbit {
using namespace ui::page;
using ui::Hit;
using ui::draw::box;
using ui::draw::label;
using ui::draw::px;
using ui::draw::text_width;
const unsigned snow = 0xf8f8ff, coral = 0xff9982, muted = 0xd5d5e0;

struct Menu {
    ui::PageRenderer::State &s;
    lv_obj_t *screen;
    const UiView &v;
    int w, h;
    int x(int i) const {
        return (i * w + 360) / 720;
    }
    int y(int i) const {
        return (i * h + 135) / 270;
    }
    lv_area_t rect(int l, int t, int width, int height) const {
        return area(x(l), y(t), x(l + width) - x(l), y(t + height) - y(t));
    }
    bool caption(const char *text, int l, int cy, int width, const lv_font_t *font, unsigned ink,
                 bool center = false) const {
        if (!text[0]) {
            return true;
        }
        if (text_width(text, font) > x(width)) {
            font = s.fonts.line;
        }
        auto *obj = label(screen, text, font, ink, x(l), y(cy) - lv_font_get_line_height(font) / 2,
                          x(width));
        if (obj && center) {
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, 0);
        }
        return obj != NULL;
    }
    bool surface(int l, int t, int width, int height, bool selected, int radius = 13) const {
        const unsigned mark = v.appPicked ? 0xffbe55 : 0xff9078;
        auto *obj = box(screen, x(l), y(t), x(width), y(height), selected ? 0xe67a64 : 0x7d7398,
                        selected ? LV_OPA_20 : LV_OPA_10, y(radius));
        if (!obj) {
            return false;
        }
        lv_obj_set_style_bg_grad_color(obj, lv_color_hex(selected ? 0x703738 : 0x282639), 0);
        lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_HOR, 0);
        lv_obj_set_style_border_color(obj, lv_color_hex(selected ? mark : 0xb4a1ad), 0);
        lv_obj_set_style_border_width(obj, selected ? px(1) : 1, 0);
        lv_obj_set_style_border_opa(obj, selected ? LV_OPA_COVER : LV_OPA_20, 0);
        return true;
    }
    bool arrow(int l, int cy, bool back, unsigned ink) const {
        static const lv_point_precise_t path[][3] = {{{0, 0}, {5, 5}, {0, 10}},
                                                     {{0, 0}, {10, 10}, {0, 20}},
                                                     {{5, 0}, {0, 5}, {5, 10}},
                                                     {{10, 0}, {0, 10}, {10, 20}}};
        auto *line = lv_line_create(screen);
        if (!line) {
            return false;
        }
        lv_line_set_points(line, path[(back ? 2 : 0) + ui::draw::density() - 1], 3);
        lv_obj_set_pos(line, x(l), y(cy) - px(5));
        lv_obj_set_style_line_color(line, lv_color_hex(ink), 0);
        lv_obj_set_style_line_width(line, px(2), 0);
        lv_obj_set_style_line_rounded(line, true, 0);
        return true;
    }
    bool header() const {
        if (!v.appViewSelector && !surface(16, 10, 30, 30, false, 15)) {
            return false;
        }
        if (v.appViewSelector) {
            if (v.focus == v.appTiles + 1 && !surface(642, 6, 30, 30, true, 15)) {
                return false;
            }
            for (int i = 0; i < 4; i++) {
                if (!box(screen, x(651 + 7 * (i % 2)), y(15 + 7 * (i / 2)), x(5), y(5), snow,
                         LV_OPA_COVER, px(1))) {
                    return false;
                }
            }
            s.target(rect(641, 5, 32, 32), Hit::kTab, 0);
            s.target(rect(677, 5, 32, 32), Hit::kSlot, s.p->gear_slot());
            auto *gear =
                box(screen, x(687), y(15), y(12), y(12), 0, LV_OPA_TRANSP, LV_RADIUS_CIRCLE);
            if (!gear) {
                return false;
            }
            lv_obj_set_style_radius(gear, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(gear, px(2), 0);
            lv_obj_set_style_border_color(gear, lv_color_hex(snow), 0);
            static const int offset[] = {0, 4, 6, 4, 0, -4, -6, -4};
            for (int i = 0; i < 8; ++i) {
                if (!box(screen, x(693 + offset[i]) - px(1), y(21 + offset[(i + 2) % 8]) - px(1),
                         px(2), px(2), snow, LV_OPA_COVER, LV_RADIUS_CIRCLE)) {
                    return false;
                }
            }
            if (v.focus == v.appTiles && !surface(678, 6, 30, 30, true, 15)) {
                return false;
            }
        } else {
            s.target(rect(12, 6, 38, 38), Hit::kSlot, kItems);
            if (!arrow(28, 25, true, snow)) {
                return false;
            }
        }
        if (v.busy && !box(screen, x(v.appViewSelector ? 567 : 187), y(v.appViewSelector ? 19 : 23),
                           x(16), y(4), coral, LV_OPA_COVER, y(2))) {
            return false;
        }
        const auto link = s.p->header.link;
        if ((link == ui::kLinkUsb || link == ui::kLinkWifi) &&
            link_icon(s.colors, screen, link, x(v.appViewSelector ? 602 : 212),
                      y(v.appViewSelector ? 7 : 11), y(28))) {
            return false;
        }
        if (!v.appViewSelector) {
            if (text_width(v.title, s.fonts.item) > x(246)) {
                if (!ui::draw::paragraph(screen, v.title, s.fonts.item, snow, x(24), y(41), x(246),
                                         2)) {
                    return false;
                }
            } else if (!caption(v.title, 24, 58, 246,
                                text_width(v.title, s.fonts.title) <= x(246) ? s.fonts.title
                                                                             : s.fonts.item,
                                snow)) {
                return false;
            }
        }
        return true;
    }
    bool symbol(int cx, int cy, int index, unsigned ink) const {
        static lv_point_precise_t points[6][3][12];
        int side = y(v.appViewSelector ? 22 : 34);
        for (int k = 0; k < 3; ++k) {
            const auto &path = sections::glyphs[index][k];
            if (!path.count) {
                continue;
            }
            for (int j = 0; j < path.count; ++j) {
                points[index][k][j].x = path.pts[j].x * side / 36;
                points[index][k][j].y = path.pts[j].y * side / 36;
            }
            auto *line = lv_line_create(screen);
            if (!line) {
                return false;
            }
            lv_line_set_points(line, points[index][k], static_cast<uint32_t>(path.count));
            lv_obj_set_pos(line, x(cx) - side / 2, y(cy) - side / 2);
            lv_obj_set_style_line_color(line, lv_color_hex(ink), 0);
            lv_obj_set_style_line_width(line, px(2), 0);
            lv_obj_set_style_line_rounded(line, true, 0);
        }
        return true;
    }
    bool section(size_t index, int l, int t, int width, int height) const {
        const bool active = index == v.focus;
        const int cy = t + height / 2;
        if (!surface(l, t, width, height, active)) {
            return false;
        }
        if (index == 6) {
            return caption(v.items[index], l, cy, width, s.fonts.line, active ? snow : muted, true);
        }
        if (!symbol(l + 26, cy, static_cast<int>(index), active ? snow : 0xe9e9fa)) {
            return false;
        }
        if (text_width(v.items[index], s.fonts.line) > x(width - 56)) {
            return ui::draw::paragraph(screen, v.items[index], s.fonts.line, snow, x(l + 50),
                                       y(cy) - lv_font_get_line_height(s.fonts.line), x(width - 56),
                                       2);
        }
        return caption(v.items[index], l + 50, cy, width - 56, s.fonts.item, snow);
    }
    bool row(size_t index, int l, int t, int width, int height) const {
        const bool active = index == v.focus;
        int left = l + 18, cy = t + height / 2;
        if (active && !surface(l, t, width, height, true, 11)) {
            return false;
        }
        if (v.appViewSelector) {
            const auto *icon = appIconImage(v.appIcons[index], true);
            if (icon && icon->header.w) {
                auto *image = lv_image_create(screen);
                if (!image) {
                    return false;
                }
                lv_image_set_src(image, icon);
                lv_obj_set_pos(image, x(left + 14) - int(icon->header.w) / 2,
                               y(cy) - int(icon->header.h) / 2);
                lv_image_set_scale(image, static_cast<uint32_t>(y(27) * 256 / icon->header.w));
            } else {
                char initial[] = {v.items[index][0], 0};
                if (!surface(left, cy - 13, 26, 26, false, 7) ||
                    !caption(static_cast<unsigned char>(initial[0]) < 128 ? initial : "?", left, cy,
                             26, s.fonts.line, snow, true)) {
                    return false;
                }
            }
            left += 43;
            if (v.appActive[index] && !box(screen, x(l + width - 49), y(cy - 3), y(6), y(6),
                                           0x62efc9, LV_OPA_COVER, LV_RADIUS_CIRCLE)) {
                return false;
            }
        }
#ifdef NBT_MACOS_PREVIEW
        // Keep the Mac theme samples in the same scrolling rows as the head unit.
        if (v.screen == Choice && v.itemCount == 12 && !strncmp(v.items[0], "apple design", 12)) {
            if (!ui::page::themeSample(screen, index, x(left), y(cy - 16), x(84), y(32))) {
                return false;
            }
            left += 96;
        }
#endif
        if (v.itemStyle[index] == ItemOn || v.itemStyle[index] == ItemOff) {
            const bool on = v.itemStyle[index] == ItemOn;
            const int track = l + width - 58;
            char key[kItemTextMax + 1];
            const char *split = strchr(v.items[index], ':');
            if (!split) {
                split = strstr(v.items[index], "：");
            }
            const auto n =
                split ? static_cast<size_t>(split - v.items[index]) : strlen(v.items[index]);
            memcpy(key, v.items[index], n);
            key[n] = 0;
            return caption(key, left, cy, track - left - 12, s.fonts.item, snow) &&
                   box(screen, x(track), y(cy - 10), x(38), y(20), on ? 0x18bca3 : 0x595767,
                       LV_OPA_COVER, LV_RADIUS_CIRCLE) &&
                   box(screen, x(track + (on ? 20 : 2)), y(cy - 8), y(16), y(16), snow,
                       LV_OPA_COVER, LV_RADIUS_CIRCLE);
        }
        const int room = l + width - left - (v.appViewSelector ? 57 : 40);
        const char *value =
            (v.screen == Settings || v.screen == Shortcuts) ? strstr(v.items[index], ": ") : NULL;
        if (value && value[2] && text_width(v.items[index], s.fonts.line) < x(room - 24)) {
            char key[kItemTextMax + 1];
            size_t n = static_cast<size_t>(value - v.items[index]);
            memcpy(key, v.items[index], n);
            key[n] = 0;
            int space = (text_width(value + 2, s.fonts.line) + 1) * 720 / w + 2;
            if (!caption(key, left, cy, room - space - 20, s.fonts.item, snow) ||
                !caption(value + 2, left + room - space, cy, space, s.fonts.line,
                         active ? snow : 0xe1e0f6)) {
                return false;
            }
        } else if (active && text_width(v.items[index], s.fonts.line) > x(room) &&
                   y(height) >= 2 * lv_font_get_line_height(s.fonts.line)) {
            if (!ui::draw::paragraph(screen, v.items[index], s.fonts.line, snow, x(left),
                                     y(cy) - lv_font_get_line_height(s.fonts.line), x(room), 2)) {
                return false;
            }
        } else if (!caption(v.items[index], left, cy, room, s.fonts.item, 0xf6f5ff)) {
            return false;
        }
        return arrow(l + width - 24, cy, false, active ? coral : muted);
    }
};

} // namespace orbit
} // namespace gui
} // namespace nbt
