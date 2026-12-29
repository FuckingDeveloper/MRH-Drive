// SPDX-License-Identifier: MPL-2.0
#include "menus.hpp"
#include "home.hpp"
#include "nbt/gui/app_icons.hpp"
#include "nbt/ui/draw.hpp"
#include <algorithm>
#include <cstring>

namespace preview {
bool hasBack() {
    using namespace nbt::gui;
    if (!useHome()) {
        return false;
    }
    const auto &v = currentView();
    return v.screen != Apps && !v.modal.shown && !v.busy && !v.installCard && v.screen != Loading &&
           v.screen != Progress && v.screen != Restarting && v.screen != Waiting;
}
bool backHit(int x, int y) {
    const int r = nbt::ui::draw::px(15);
    const int dx = x - nbt::ui::draw::px(31), dy = y - nbt::ui::draw::px(24);
    return hasBack() && dx * dx + dy * dy <= r * r;
}
} // namespace preview

namespace nbt {
namespace ui {
namespace draw {
int stock_backdrop(const Palette &, lv_obj_t *, int32_t, int32_t, int32_t);
int32_t stock_title_inset(const Palette &);

int32_t title_inset(const Palette &c) {
    if (!preview::useHome()) {
        return stock_title_inset(c);
    }
    return preview::hasBack() ? px(40) : px(8);
}

int backdrop(const Palette &c, lv_obj_t *screen, int32_t w, int32_t h, int32_t header) {
    if (!preview::useHome() ||
        (preview::design() == preview::Orbit && preview::currentView().showsOrbitRoad())) {
        return stock_backdrop(c, screen, w, h, header);
    }
    if (!preview::wallpaper(screen, c, w, h) ||
        !box(screen, 0, 0, w, h, c.deep, preview::design() > preview::Apple ? LV_OPA_50 : LV_OPA_30,
             0)) {
        return -1;
    }
    if (preview::hasBack()) {
        const int r = px(15);
        const int x = px(31), y = px(24);
        if (!page::glass(screen, x - r, y - r, 2 * r, 2 * r, r, 0xffffff, LV_OPA_10, false)) {
            return -1;
        }
        static const lv_point_precise_t one[] = {{6, 0}, {0, 6}, {6, 12}};
        static const lv_point_precise_t two[] = {{12, 0}, {0, 12}, {12, 24}};
        auto *arrow = lv_line_create(screen);
        if (!arrow) {
            return -1;
        }
        lv_line_set_points(arrow, density() == 2 ? two : one, 3);
        lv_obj_set_pos(arrow, x - px(4), y - px(6));
        lv_obj_set_style_line_color(arrow, lv_color_hex(c.foreground), 0);
        lv_obj_set_style_line_width(arrow, px(2), 0);
        lv_obj_set_style_line_rounded(arrow, true, 0);
    }
    return 0;
}
} // namespace draw

namespace page {
using State = PageRenderer::State;
using draw::box;
using draw::px;
int stock_list(State &, lv_obj_t *, int32_t, int32_t, int32_t);

bool glass(lv_obj_t *parent, int x, int y, int w, int h, int radius, uint32_t color, lv_opa_t fill,
           bool focus) {
    const bool styled = preview::design() > preview::Apple;
    const auto &c = palette(kThemeBmw);
    if (styled && h > px(30)) {
        radius = px(c.radius);
    }
    auto *surface = box(parent, x, y, w, h, color, fill, radius);
    if (!surface) {
        return false;
    }
    lv_obj_set_style_border_width(surface, focus ? px(2) : 1, 0);
    lv_obj_set_style_border_color(surface, styled ? lv_color_hex(c.accent) : lv_color_white(), 0);
    lv_obj_set_style_border_opa(surface,
                                focus                                              ? LV_OPA_COVER
                                : styled && preview::design() == preview::Vector84 ? LV_OPA_60
                                                                                   : LV_OPA_20,
                                0);
    return true;
}

bool drawIcon(lv_obj_t *parent, const lv_image_dsc_t *icon, int x, int y, int side) {
    if (!icon || !icon->header.w) {
        return box(parent, x, y, side, side, 0x7087be, LV_OPA_70, side / 4);
    }
    lv_obj_t *img = lv_image_create(parent);
    if (!img) {
        return false;
    }
    lv_image_set_src(img, icon);
    lv_image_set_pivot(img, 0, 0);
    lv_image_set_scale(img, (side * 256 + icon->header.w / 2) / icon->header.w);
    lv_obj_set_pos(img, x, y);
    return true;
}

namespace {
bool rowText(State &s, lv_obj_t *body, const Item &item, size_t i, int x, int center, int w,
             int height) {
    const auto &v = preview::currentView();
    const bool focus = i == s.p->focus;
    int last = x + w;
    const int arrowX = last - px(6);
    const Palette &c = s.colors;
    if (v.appViewSelector) {
        const int side = std::min(px(28), height - px(8));
        if (!drawIcon(body, gui::appIconImage(v.appIcons[i], false), x, center - side / 2, side)) {
            return false;
        }
        x += side + px(11);
    }
    if (item.flags & kItemActive) {
        if (!box(body, x, center - px(3), px(6), px(6), 0x66efb8, LV_OPA_COVER, px(3))) {
            return false;
        }
        x += px(12);
    }
    const bool warning = (v.screen == gui::Uninstall || v.screen == gui::FileDelete ||
                          v.screen == gui::PhoneForget || v.screen == gui::SshConfirm ||
                          v.screen == gui::RestartIdrive) &&
                         i > 0;
    if (item.value && *item.value) {
        const auto *font = s.fonts.line;
        const int space = std::min(draw::text_width(item.value, font) + px(2), (last - x) / 2);
        last -= space + px(18);
        if (!draw::label(body, item.value, font, focus ? c.foreground : c.muted, last,
                         center - lv_font_get_line_height(font) / 2, space)) {
            return false;
        }
    }
    const char *text = item.text ? item.text : "";
    const auto *font =
        draw::text_width(text, s.fonts.item) > last - x - px(20) ? s.fonts.line : s.fonts.item;
    const int line = lv_font_get_line_height(font);
    if (*text && !draw::label(body, text, font, warning ? c.action : c.foreground, x,
                              center - line / 2, last - x - px(18))) {
        return false;
    }
    if (focus || item.style == kItemAction) {
        static const lv_point_precise_t one[] = {{0, 0}, {4, 5}, {0, 10}};
        static const lv_point_precise_t two[] = {{0, 0}, {8, 10}, {0, 20}};
        auto *arrow = lv_line_create(body);
        if (!arrow) {
            return false;
        }
        lv_line_set_points(arrow, draw::density() == 2 ? two : one, 3);
        lv_obj_set_pos(arrow, arrowX, center - px(5));
        lv_obj_set_style_line_width(arrow, px(2), 0);
        lv_obj_set_style_line_color(arrow, lv_color_hex(focus ? c.foreground : c.muted), 0);
        lv_obj_set_style_line_rounded(arrow, true, 0);
    }
    return true;
}
} // namespace

int list(State &s, lv_obj_t *screen, int32_t right, int32_t top, int32_t bottom) {
    if (!preview::useHome()) {
        return stock_list(s, screen, right, top, bottom);
    }
    const auto &v = preview::currentView();
    const Page &p = *s.p;
    const size_t count = p.item_count();
    if (!count) {
        return stock_list(s, screen, right, top, bottom);
    }
    const int margin = px(24);
    const int w = right + px(draw::kMargin);
    if (v.appViewSelector) {
        lv_obj_clean(screen);
        s.target_count = 0;
        if (!preview::wallpaper(screen, s.colors, w, bottom) ||
            !launcherHeader(s, screen, w, bottom, margin, px(25), false)) {
            return -1;
        }
        top = px(49);
    }
    const int left = margin;
    const int width = w - 2 * margin;
    const int available = bottom - top - px(8);
    if (v.screen == gui::Choice && count == 12 && v.itemCount == count &&
        !strncmp(v.items[0], "apple design", 12) && available >= px(132) && width >= px(520)) {
        return swatches(s, screen, left, top, width, available);
    }
    if (v.screen == gui::SettingsSections && (count == 6 || count == 7) && available >= px(130)) {
        return sections(s, screen, left, top, width, available);
    }
    const int minRow = lv_font_get_line_height(s.fonts.item) + px(8);
    if (available < minRow || width < px(80)) {
        return stock_list(s, screen, right, top, bottom);
    }
    const int gap = px(4);
    const int ideal = px(v.appViewSelector ? 42 : 40);
    int height = std::min(ideal, available / static_cast<int>(count));
    if (height < minRow) {
        height = std::min(ideal, available / std::max(1, available / px(36)));
    }
    height = std::max(minRow, height);
    const size_t visible = std::min(count, static_cast<size_t>(available / height));
    const auto title = hash_text(kSeed, p.title);
    size_t first = (s.list_title == title && s.list_count == count && s.list_rows == visible)
                       ? static_cast<size_t>(s.list_scroll / height)
                       : 0;
    if (p.focus < count) {
        if (p.focus < first) {
            first = p.focus;
        }
        if (p.focus >= first + visible) {
            first = p.focus - visible + 1;
        }
    }
    first = std::min(first, count - visible);
    const int total = static_cast<int>(visible) * height;
    const int scroll = static_cast<int>(first) * height;
    s.row_height = height;
    s.rows_in_sight = visible;
    s.list_title = title;
    s.list_scroll = scroll;
    s.list_rows = visible;
    s.list_count = count;
    Drawn &d = s.next;
    d.list = area(0, top, w, total);
    d.rows = visible;
    d.first = first;
    d.scroll = scroll;
    auto *clip = box(screen, left, top, width, total, 0, LV_OPA_TRANSP, 0);
    if (!clip) {
        return -1;
    }
    lv_obj_set_scrollable(clip, false);
    for (size_t j = 0; j < visible; ++j) {
        const int y = static_cast<int>(j) * height;
        if (!glass(clip, 0, y, width, height - gap, px(11), s.colors.panel, LV_OPA_70, false)) {
            return -1;
        }
    }
    if (p.focus >= first && p.focus < first + visible) {
        lv_opa_t opacity = LV_OPA_COVER;
        const auto dest = area(0, static_cast<int>(p.focus) * height, width, height - gap);
        const auto pos = cursor_place(s, hash_value(title, count), dest, height * 4, &opacity);
        const int y = pos.y1 - scroll;
        auto *cursor = box(clip, 0, y, width, height - gap, 0, LV_OPA_TRANSP, 0);
        if (!cursor || !glass(cursor, 0, 0, width, height - gap, px(11),
                              v.appPicked ? 0x985922 : s.colors.highlight, LV_OPA_70, true)) {
            return -1;
        }
        lv_obj_set_style_opa(cursor, opacity, 0);
        d.cursor.area = area(left, top + y, width, height - gap);
        d.cursor.area.y1 = std::max(d.cursor.area.y1, d.list.y1);
        d.cursor.area.y2 = std::min(d.cursor.area.y2, d.list.y2);
        d.cursor.key = hash_value(hash_value(hash_value(kSeed, y), opacity), v.appPicked);
    }
    for (size_t j = 0; j < visible; ++j) {
        const size_t index = first + j;
        const int y = static_cast<int>(j) * height;
        Item item{};
        p.items->get(index, item);
        if (!rowText(s, clip, item, index, px(14), y + (height - gap) / 2, width - px(28),
                     height - gap)) {
            return -1;
        }
        d.row[j].area = area(left, top + y, width, height - gap);
        d.row[j].key = item_key(p, item, index);
        s.target(d.row[j].area, Hit::kSlot, index);
    }
    if (visible < count) {
        const int length = total * static_cast<int>(visible) / static_cast<int>(count);
        const int y =
            top + (total - length) * static_cast<int>(first) / static_cast<int>(count - visible);
        if (!box(screen, w - margin / 2, y, px(3), length, 0xffffff, LV_OPA_70, px(2))) {
            return -1;
        }
    }
    return 0;
}
} // namespace page
} // namespace ui
} // namespace nbt
