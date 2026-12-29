// SPDX-License-Identifier: MPL-2.0
#include "menus.hpp"
#include "nbt/gui/section_paths.hpp"
#include "nbt/ui/draw.hpp"
#include "themes.hpp"
#include <algorithm>
namespace nbt {
namespace ui {
namespace page {
namespace {
using draw::box;
using draw::px;
bool symbol(lv_obj_t *screen, int x, int y, int i) {
    static const uint32_t colors[] = {0x2796ff, 0x9664fa, 0xf64e7e, 0x22be92, 0xff9836, 0x7087ac};
    static lv_point_precise_t points[6][3][12];
    const bool styled = preview::design() > preview::Apple;
    const auto &c = palette(kThemeBmw);
    auto *tile = box(screen, x, y, px(36), px(36), styled ? c.accent : colors[i],
                     styled ? LV_OPA_10 : LV_OPA_COVER, px(styled ? std::min(10, c.radius) : 10));
    if (!tile) {
        return false;
    }
    lv_obj_set_style_bg_grad_color(
        tile, lv_color_mix(lv_color_hex(colors[i]), lv_color_hex(0x001343), 150), 0);
    if (!styled) {
        lv_obj_set_style_bg_grad_dir(tile, LV_GRAD_DIR_VER, 0);
    }
    for (int k = 0; k < 3; ++k) {
        const auto &path = gui::sections::glyphs[i][k];
        if (!path.count) {
            continue;
        }
        for (int j = 0; j < path.count; ++j) {
            points[i][k][j].x = path.pts[j].x * draw::density();
            points[i][k][j].y = path.pts[j].y * draw::density();
        }
        auto *line = lv_line_create(tile);
        if (!line) {
            return false;
        }
        lv_line_set_points(line, points[i][k], path.count);
        lv_obj_set_style_line_color(line, styled ? lv_color_hex(c.accent) : lv_color_white(), 0);
        lv_obj_set_style_line_width(line, px(2), 0);
        lv_obj_set_style_line_rounded(line, true, 0);
    }
    return true;
}
} // namespace

int sections(PageRenderer::State &s, lv_obj_t *parent, int left, int y, int width, int height) {
    const Page &p = *s.p;
    const int gap = px(7), bottom = p.item_count() == 7 ? px(32) : 0,
              cellH = (height - bottom - 2 * gap) / 2;
    const int cellW = (width - 2 * gap) / 3;
    Drawn &d = s.next;
    d.list = area(left, y, width, height);
    d.rows = p.item_count();
    s.row_height = cellH + gap;
    s.rows_in_sight = d.rows;
    for (size_t i = 0; i < d.rows; ++i) {
        Item item{};
        p.items->get(i, item);
        const bool reset = i == 6, focused = i == p.focus;
        const int w = reset ? std::min(width, px(260)) : cellW;
        const int h = reset ? bottom : cellH;
        const int x = left + (reset ? (width - w) / 2 : static_cast<int>(i % 3) * (w + gap));
        const int top = y + (reset ? height - bottom : static_cast<int>(i / 3) * (h + gap));
        if (!glass(parent, x, top, w, h, reset ? h / 2 : px(14),
                   focused ? s.colors.highlight : s.colors.panel, focused ? LV_OPA_80 : LV_OPA_70,
                   focused)) {
            return -1;
        }
        if (!reset && !symbol(parent, x + px(11), top + (h - px(36)) / 2, static_cast<int>(i))) {
            return -1;
        }
        const int inset = px(reset ? 10 : 56);
        const int room = w - inset - px(10);
        const auto *font = !reset && draw::text_width(item.text, s.fonts.item) <= room
                               ? s.fonts.item
                               : s.fonts.line;
        auto *label = draw::label(parent, item.text, font, s.colors.foreground, x + inset,
                                  top + (h - lv_font_get_line_height(font)) / 2, room);
        if (!label) {
            return -1;
        }
        if (reset) {
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        }
        d.row[i].area = area(x, top, w, h);
        d.row[i].key = item_key(p, item, i);
        s.target(d.row[i].area, Hit::kSlot, i);
    }
    return 0;
}
} // namespace page
} // namespace ui
} // namespace nbt
