// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/orbit_layout.hpp"
#include "orbit_panel.hpp"
namespace nbt {
namespace gui {
void orbitDialog(ui::PageRenderer::State &s) {
    auto &c = s.colors;
    c.dialog = 0x171828;
    c.foreground = 0xf9f8ff;
    c.muted = 0xcdccdb;
    c.accent = 0xff977e;
    c.rule = 0x595265;
    c.highlight = 0x88473f;
    c.highlight_fade = 0x492f42;
    c.radius = ui::draw::px(10);
    c.edge = c.underline = 0;
}
namespace {
using namespace orbit;
// A short status fits below the tyres. Longer explanations (file usage,
// status and the pre-test instructions) need the width of the glass panel.
// Return the space reserved above the rows in logical coordinates.
int notes(const Menu &m) {
    auto &d = m.s.next;
    const auto &v = m.v;
    const auto *font = m.s.fonts.line;
    d.lines.area = none();
    if (!v.lineCount) {
        return 0;
    }
    for (size_t i = 0; i < v.lineCount; ++i) {
        d.lines.key = hash_text(d.lines.key, v.lines[i]);
    }
    const int line = lv_font_get_line_height(font);
    lv_point_t size;
    if (v.lineCount <= 2 && v.screen != SelfTest && v.screen != Status) {
        char note[2 * kTextMax + 2];
        snprintf(note, sizeof(note), "%s%s%s", v.lines[0], v.lineCount > 1 ? " " : "",
                 v.lineCount > 1 ? v.lines[1] : "");
        lv_text_get_size(&size, note, font, 0, 0, m.x(248), LV_TEXT_FLAG_NONE);
        if (size.y <= line * 3 || v.screen == SettingsSections || v.appViewSelector) {
            d.lines.area = m.rect(0, 209, 278, 61);
            const bool single = size.y <= line;
            if (note[0] &&
                !ui::draw::paragraph(m.screen, note, font, snow, m.x(20), m.y(single ? 234 : 211),
                                     m.x(248), single ? 1 : 3)) {
                return -1;
            }
            return 0;
        }
    }
    int top = m.y(26);
    for (size_t i = 0; i < v.lineCount; ++i) {
        if (!v.lines[i][0]) {
            continue;
        }
        lv_text_get_size(&size, v.lines[i], font, 0, 0, m.x(366), LV_TEXT_FLAG_NONE);
        if (top + size.y > m.y(204) ||
            !ui::draw::paragraph(m.screen, v.lines[i], font, snow, m.x(306), top, m.x(366),
                                 size.y / line)) {
            return -1; // Keep the standard page if the instructions cannot fit.
        }
        top += size.y + m.y(4);
    }
    const int offset = (top * 270 + m.h - 1) / m.h - 10;
    d.lines.area = m.rect(296, 20, 388, offset);
    return offset;
}

int drawMenu(void *context, const ui::DrawContext &where) {
    auto &s = *static_cast<ui::PageRenderer::State *>(where.kit);
    const auto &v = *static_cast<const UiView *>(context);
    const int w = where.left + where.right, h = where.left + where.bottom;
    auto *texture = orbitTexture(static_cast<unsigned>(w), static_cast<unsigned>(h),
                                 v.appViewSelector ? ListArt : MenuArt);
    if (!texture) {
        return -1;
    }
    lv_obj_clean(where.screen);
    s.target_count = 0;
    orbitDialog(s);
    auto *bg = lv_image_create(where.screen);
    if (!bg) {
        return -1;
    }
    lv_image_set_src(bg, texture);
    Menu m{s, where.screen, v, w, h};
    auto &d = s.next;
    // Every menu shares the same camera. Travel invalidates just this crop,
    // independently of the heading, notes, glass and touch targets.
    d.custom.area = m.rect(ListRoadLeft, 50 + ListDrop, ListRoadEnd - ListRoadLeft, 154);
    d.custom.key = hash_value(hash_value(kSeed, v.orbitPhase), v.brakeLight);
    if (!drawRoad(where.screen, *texture, d.custom.area, v)) {
        return -1;
    }
    const auto firstControl = lv_obj_get_child_count(where.screen);
    const int offset = notes(m);
    if (offset < 0 || !m.header()) {
        return -1;
    }
    // A changed layout may also move the separators and the scroll track.
    d.layout = hash_value(hash_value(hash_value(d.layout, v.screen), offset), v.orbitFade);
    const bool tiles = v.screen == SettingsSections;
    const size_t count = s.p->item_count();
    if (!count) {
        return -1;
    }
    size_t rows = tiles || count < 5 ? count : 5;
    const int available = 234 - offset;
    while (offset && rows > 1 && static_cast<int>(rows) * 40 > available) {
        --rows;
    }
    size_t first = v.focus < count ? v.focus / rows * rows : 0;
    if (first + rows > count) {
        first = count - rows;
    }
    int pitch = tiles               ? (rows == 7 ? 67 : 78)
                : v.appViewSelector ? 40
                : rows <= 3         ? 60
                : rows == 4         ? 53
                                    : 45;
    if (offset && static_cast<int>(rows) * pitch > available) {
        pitch = available / static_cast<int>(rows);
    }
    const int top = tiles               ? 18
                    : v.appViewSelector ? 53
                                        : (270 + offset - static_cast<int>(rows) * pitch) / 2;
    s.row_height = m.y(pitch);
    s.rows_in_sight = rows;
    d.rows = rows;
    d.first = first;
    d.list = v.appViewSelector ? m.rect(278, 45, 442, 215) : m.rect(278, 0, 442, 270);
    d.header.area = v.appViewSelector ? m.rect(550, 0, 170, 44) : m.rect(0, 0, 278, 88);
    d.header.key = header_key(*s.p);

    for (size_t j = 0; j < rows; ++j) {
        const int n = static_cast<int>(j);
        const size_t i = first + j;
        int left = 291, t = top + n * pitch, width = 398, height = pitch - 2;
        if (tiles) {
            left = 285 + n % 2 * 210;
            t = top + n / 2 * pitch;
            width = n == 6 ? 410 : 200;
            height = n == 6 ? 34 : pitch - 8;
            if (!m.section(i, left, t, width, height)) {
                return -1;
            }
        } else {
            if (j && !box(where.screen, m.x(308), m.y(t - 1), m.x(362), 1, snow, LV_OPA_10, 0)) {
                return -1;
            }
            if (!m.row(i, left, t, width, height)) {
                return -1;
            }
        }
        ui::Item item = {};
        s.p->items->get(i, item);
        d.row[j].area = m.rect(left - 1, t - 1, width + 2, height + 2);
        d.row[j].key = hash_value(item_key(*s.p, item, i), v.appViewSelector ? v.appIcons[i] : 0);
        s.target(m.rect(left, t, width, height), Hit::kSlot, i);
    }
    if (count > rows) {
        const int track = v.appViewSelector ? 53 : 25 + offset;
        const int span = offset ? 220 - offset : 198;
        const int length = static_cast<int>(rows) * span / static_cast<int>(count);
        const int start =
            track + static_cast<int>(first) * (span - length) / static_cast<int>(count - rows);
        if (!box(where.screen, m.x(705), m.y(track), px(2), m.y(span), snow, LV_OPA_10, px(1)) ||
            !box(where.screen, m.x(705), m.y(start), px(2), m.y(length), coral, LV_OPA_COVER,
                 px(1))) {
            return -1;
        }
    }
    if (v.orbitFade) {
        for (auto i = firstControl; i < lv_obj_get_child_count(where.screen); ++i) {
            auto *child = lv_obj_get_child(where.screen, static_cast<int32_t>(i));
            lv_obj_set_style_opa(child, static_cast<lv_opa_t>(255 - v.orbitFade), 0);
        }
    }
    return 0;
}
} // namespace

void orbitMenu(const UiView &v, ui::Page &page, ui::Custom &custom) {
    // Empty phone/file menus still offer Back or Import and a status line.
    page.art = NULL;
    auto key = hash_text(hash_value(kSeed, v.screen), v.title);
    for (size_t i = 0; i < v.lineCount; ++i) {
        key = hash_text(key, v.lines[i]);
    }
    key = hash_value(hash_value(key, v.orbitPhase), v.orbitFade);
    if (v.appViewSelector) {
        for (size_t i = 0; i < v.appTiles; ++i) {
            key = hash_value(key, v.appIcons[i]);
        }
    }
    custom.key = hash_value(hash_value(key, v.appPicked), v.brakeLight);
    custom.draw = drawMenu;
    custom.context = const_cast<UiView *>(&v);
    page.line_count = 0;
    page.aside = NULL;
    page.custom = &custom;
}
} // namespace gui
} // namespace nbt
