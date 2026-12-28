// SPDX-License-Identifier: MPL-2.0
// Launcher layout for the macOS design preview. Keep the pinned SDK's Page,
// hit slots, focus animation, dirty rectangles and dialog compositor.
#include "home.hpp"
#include "nbt/gui/app_icons.hpp"
#include "nbt/gui/ui_view.hpp"
#include "nbt/ui/draw.hpp"
#include "page_state.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace nbt {
namespace ui {
namespace page {
int stock_grid(PageRenderer::State &, lv_obj_t *, int32_t, int32_t, int32_t);
namespace {
using draw::box;
using draw::px;
using State = PageRenderer::State;

bool caption(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color, int x,
             int center, int width, bool centered = true) {
    if (!text || !*text || width < 1) {
        return true;
    }
    lv_obj_t *l = draw::label(parent, text, font, color, x,
                              center - lv_font_get_line_height(font) / 2, width);
    if (!l) {
        return false;
    }
    if (centered) {
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }
    return true;
}

bool outline(lv_obj_t *parent, int x, int y, int side, int radius, int stroke, uint32_t color,
             lv_opa_t opacity) {
    lv_obj_t *ring = box(parent, x, y, side, side, 0, LV_OPA_TRANSP, radius);
    if (!ring) {
        return false;
    }
    lv_obj_set_style_radius(ring, radius, 0);
    lv_obj_set_style_border_width(ring, stroke, 0);
    lv_obj_set_style_border_color(ring, lv_color_hex(color), 0);
    lv_obj_set_style_border_opa(ring, opacity, 0);
    return true;
}

bool action(State &s, lv_obj_t *parent, int cx, int cy, bool settings) {
    const Page &p = *s.p;
    const size_t slot = settings ? p.gear_slot() : p.tabs_slot();
    const bool selected = p.focus == slot;
    const int r = px(15);
    const uint32_t ink = selected ? 0x14182b : 0xf0f4ff;
    if (!box(parent, cx - r, cy - r, 2 * r, 2 * r, 0xffffff, selected ? LV_OPA_COVER : LV_OPA_10,
             r) ||
        !outline(parent, cx - r, cy - r, 2 * r, r, 1, 0xffffff, LV_OPA_30)) {
        return false;
    }
    if (settings) {
        // LVGL retains line coordinates while the home canvas is visible.
        static lv_point_precise_t spokes[8][2];
        for (int j = 0; j < 8; ++j) {
            for (int k = 0; k < 2; ++k) {
                const int radius = px(k ? 9 : 6);
                spokes[j][k].x = px(10) + std::round(radius * std::cos(j * 0.78539816));
                spokes[j][k].y = px(10) + std::round(radius * std::sin(j * 0.78539816));
            }
            lv_obj_t *spoke = lv_line_create(parent);
            if (!spoke) {
                return false;
            }
            lv_line_set_points(spoke, spokes[j], 2);
            lv_obj_set_pos(spoke, cx - px(10), cy - px(10));
            lv_obj_set_style_line_width(spoke, px(3), 0);
            lv_obj_set_style_line_color(spoke, lv_color_hex(ink), 0);
        }
        if (!outline(parent, cx - px(7), cy - px(7), px(14), px(7), px(2), ink, LV_OPA_COVER) ||
            !box(parent, cx - px(2), cy - px(2), px(4), px(4), ink, LV_OPA_COVER, px(2))) {
            return false;
        }
        s.target(area(cx - r, cy - r, 2 * r, 2 * r), Hit::kSlot, slot);
    } else {
        for (int j = -1; j <= 1; ++j) {
            const int y = cy + j * px(5) - px(1);
            if (!box(parent, cx - px(7), y, px(2), px(2), ink, LV_OPA_COVER, px(1)) ||
                !box(parent, cx - px(3), y, px(10), px(2), ink, LV_OPA_COVER, px(1))) {
                return false;
            }
        }
        s.target(area(cx - r, cy - r, 2 * r, 2 * r), Hit::kTab, 1);
    }
    return true;
}

bool header(State &s, lv_obj_t *screen, int w, int h, int margin, int y, bool hints) {
    const Page &p = *s.p;
    const Palette &c = s.colors;
    const int gear = w - margin - px(15), toggle = gear - px(39);
    if (!action(s, screen, gear, y, true) || !action(s, screen, toggle, y, false)) {
        return false;
    }
    int right = toggle - px(24);
    if (link_width(p.header.link)) {
        right -= link_width(p.header.link);
        if (link_icon(c, screen, p.header.link, right, y - px(12), px(24))) {
            return false;
        }
        right -= px(10);
    }
    const int titleWidth =
        std::min((right - margin) / 2, draw::text_width(p.title, s.fonts.item) + px(3));
    if (!caption(screen, p.title, s.fonts.item, c.foreground, margin, y, titleWidth, false)) {
        return false;
    }
    const bool status = p.aside && *p.aside && p.line_count;
    if (status) {
        const int x = margin + titleWidth + px(20);
        if (!box(screen, x, y - px(3), px(6), px(6), p.focus < p.item_count() ? 0x5cf4b4 : c.accent,
                 LV_OPA_COVER, px(3)) ||
            !caption(screen, p.lines[0], s.fonts.line, c.foreground, x + px(10), y,
                     right - x - px(10), false)) {
            return false;
        }
    }
    const char *hint = status ? p.aside : (p.line_count ? p.lines[0] : nullptr);
    if (hints &&
        !caption(screen, hint, s.fonts.line, c.muted, margin, h - px(20), w - margin * 2)) {
        return false;
    }
    s.next.header.area = area(0, 0, w, y + px(17));
    s.next.header.key = hash_value(s.next.header.key, s.next.lines.key);
    s.next.lines.area = area(0, h - px(34), w, px(34));
    return true;
}

bool picture(lv_obj_t *parent, const Item &item, int cx, int y, int side, const Fonts &fonts) {
    const auto *icon = static_cast<const lv_image_dsc_t *>(item.icon);
    // Prefer the existing 128px cache when a larger icon is available.
    if (icon && side > icon->header.w) {
        for (unsigned char i = 1; i <= gui::kAppsMax; ++i) {
            if (gui::appIconImage(i, draw::density() == 2) == icon && gui::appIconPreview(i)) {
                icon = gui::appIconPreview(i);
                break;
            }
        }
    }
    if (icon && icon->header.w && icon->header.h) {
        lv_obj_t *image = lv_image_create(parent);
        if (!image) {
            return false;
        }
        lv_image_set_src(image, icon);
        lv_image_set_pivot(image, 0, 0);
        lv_image_set_scale(image, (side * 256 + icon->header.w / 2) / icon->header.w);
        lv_obj_set_pos(image, cx - side / 2, y);
        return true;
    }
    const char first = item.text && *item.text ? item.text[0] : '?';
    const char initial[] = {static_cast<char>(std::toupper(static_cast<unsigned char>(first))), 0};
    return box(parent, cx - side / 2, y, side, side, 0x405989, LV_OPA_COVER, side / 4) &&
           caption(parent, initial, fonts.title, 0xffffff, cx - side / 2, y + side / 2, side);
}

bool tile(State &s, lv_obj_t *screen, const lv_area_t &cell, const Item &item, size_t index,
          int side, bool twoRows) {
    const Page &p = *s.p;
    const bool focused = p.focus == index, picked = item.flags & kItemPicked;
    const int width = cell.x2 - cell.x1 + 1, height = cell.y2 - cell.y1 + 1;
    const int gap = px(twoRows ? 5 : 12), pad = px(twoRows ? 4 : 6);
    const int top = cell.y1 + (height - side - gap - lv_font_get_line_height(s.fonts.line)) / 2;
    const int cx = cell.x1 + width / 2;
    if (!picture(screen, item, cx, top, side, s.fonts)) {
        return false;
    }
    if (focused) {
        lv_opa_t opacity = LV_OPA_COVER;
        const int size = side + 2 * pad;
        const lv_area_t dest = area(cx - size / 2, top - pad, size, size);
        const auto place = cursor_place(s, hash_value(kSeed, s.first_row), dest,
                                        std::max(width, height) + 1, &opacity);
        if (!outline(screen, place.x1, place.y1, size, side / 4 + pad, px(2),
                     picked ? 0xffc257 : 0xffffff, opacity)) {
            return false;
        }
        s.next.cursor.area = place;
        s.next.cursor.key = hash_value(hash_value(hash_value(kSeed, place.x1), place.y1), opacity);
    }
    const auto font = s.fonts.line;
    const int line = lv_font_get_line_height(font), room = width - px(12);
    const int length = draw::text_width(item.text, font);
    const int labelY = top + side + gap;
    if (focused) {
        s.name_overflows = length > room;
    }
    const bool scroll = focused && s.name_overflows;
    const int offset = scroll ? (length - room) * static_cast<int>(p.name_tick) / 40 : 0;
    lv_obj_t *clip = box(screen, cx - room / 2, labelY, room, line, 0, LV_OPA_TRANSP, 0);
    if (!clip) {
        return false;
    }
    lv_obj_set_scrollable(clip, false);
    if (!caption(clip, item.text, font, s.colors.foreground, -offset, line / 2,
                 scroll ? length + 1 : room, !scroll)) {
        return false;
    }
    if (item.flags & kItemActive) {
        const int mark = px(twoRows ? 2 : 3);
        if (!box(screen, cx - mark, labelY + line + px(2), 2 * mark, 2 * mark,
                 focused ? 0xffffff : 0x5cf4b4, LV_OPA_COVER, mark)) {
            return false;
        }
    }
    return true;
}
} // namespace

int grid(State &s, lv_obj_t *screen, int32_t right, int32_t top, int32_t bottom) {
    const Page &p = *s.p;
    const size_t n = p.item_count();
    if (!preview::useHome() || p.theme != kThemeBmw || !p.header.gear || p.header.tab_count != 2 ||
        !n) {
        return stock_grid(s, screen, right, top, bottom);
    }
    const int w = right + px(draw::kMargin), h = bottom + px(draw::kMargin);
    const size_t columns = std::min(n, size_t(5)), rows = (n + columns - 1) / columns;
    const size_t visible = std::min(rows, size_t(2));
    const bool compact = rows > 1;
    const int y = px(compact ? 20 : 29), margin = px(24);
    Item selected{};
    if (p.focus < n) {
        p.items->get(p.focus, selected);
    }
    const bool hints = !compact && (preview::showHints() || (selected.flags & kItemPicked));
    const int firstY = y + px(compact ? 18 : 21);
    const int lastY = h - px(compact ? 2 : hints ? 38 : 14);
    const int rowHeight = (lastY - firstY) / static_cast<int>(visible);
    const int width = (w - 2 * margin) / static_cast<int>(columns);
    const int side =
        std::min({px(compact ? 48 : 78), width - px(26),
                  rowHeight - lv_font_get_line_height(s.fonts.line) - px(compact ? 20 : 34)});
    if (side < px(22)) {
        return stock_grid(s, screen, right, top, bottom);
    }

    // Rebuild just the home canvas. PageRenderer composites modal dialogs afterwards.
    lv_obj_clean(screen);
    s.target_count = 0;
    if (!preview::wallpaper(screen, s.colors, w, h) || !header(s, screen, w, h, margin, y, hints)) {
        return -1;
    }
    if (n != s.last_tiles || s.first_row + visible > rows) {
        s.first_row = 0;
    }
    if (p.focus < n) {
        const size_t row = p.focus / columns;
        if (row < s.first_row) {
            s.first_row = row;
        }
        if (row >= s.first_row + visible) {
            s.first_row = row - visible + 1;
        }
    }
    s.last_tiles = n;
    s.rows_in_sight = visible;
    s.row_height = rowHeight;
    Drawn &d = s.next;
    d.first = s.first_row * columns;
    d.rows = std::min(n - d.first, visible * columns);
    d.scroll = static_cast<int>(s.first_row);
    d.list = area(0, firstY, w, lastY - firstY);
    for (size_t i = 0; i < d.rows; ++i) {
        const size_t index = d.first + i;
        const int x = margin + static_cast<int>(i % columns) * width;
        const int rowY = firstY + static_cast<int>(i / columns) * rowHeight;
        const auto cell = area(x, rowY, width, rowHeight);
        Item item{};
        p.items->get(index, item);
        if (!tile(s, screen, cell, item, index, side, compact)) {
            return -1;
        }
        s.target(cell, Hit::kSlot, index);
        d.row[i].area = cell;
        d.row[i].key = item_key(p, item, index);
    }
    if (rows > visible) {
        const int bar = (lastY - firstY) / static_cast<int>(rows);
        const int progress = firstY + bar * static_cast<int>(s.first_row);
        if (!box(screen, w - px(7), progress, px(3), bar * 2, s.colors.muted, LV_OPA_80, px(2))) {
            return -1;
        }
    }
    return 0;
}
} // namespace page
} // namespace ui
} // namespace nbt
