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
    d.lines.area = none();
    d.custom.area = m.rect(0, 0, 720, 270);
    if (v.appViewSelector) {
        // Only the left crop changes during travel. Keep the list and the
        // selected app's status out of the per-frame invalidation.
        d.custom.area = m.rect(ListRoadLeft, 50 + ListDrop, ListRoadEnd - ListRoadLeft, 154);
        d.custom.key = hash_value(kSeed, v.orbitPhase);
        if (!drawRoad(where.screen, *texture, d.custom.area, v)) {
            return -1;
        }
        d.lines.area = m.rect(0, 209, 278, 61);
        for (size_t i = 0; i < v.lineCount; ++i) {
            d.lines.key = hash_text(d.lines.key, v.lines[i]);
        }
    }
    if (!m.header()) {
        return -1;
    }
    const bool tiles = v.screen == SettingsSections;
    const size_t count = s.p->item_count();
    size_t rows = tiles || count < 5 ? count : 5;
    size_t first = v.focus < count ? v.focus / rows * rows : 0;
    if (first + rows > count) {
        first = count - rows;
    }
    const int pitch = tiles               ? (rows == 7 ? 67 : 78)
                      : v.appViewSelector ? 40
                      : rows <= 3         ? 60
                      : rows == 4         ? 53
                                          : 45;
    const int top = tiles               ? 18
                    : v.appViewSelector ? 53
                                        : (270 - static_cast<int>(rows) * pitch) / 2;
    s.row_height = m.y(pitch);
    s.rows_in_sight = rows;
    d.rows = rows;
    d.first = first;
    d.list = v.appViewSelector ? m.rect(278, 45, 442, 215) : m.rect(278, 0, 442, 270);
    if (v.appViewSelector) {
        // Our two top controls are fixed. The kit's standard sliding tabs
        // are not drawn here and must not extend a road update to the header.
        d.header.area = m.rect(550, 0, 170, 44);
        d.header.key = header_key(*s.p);
    } else {
        d.header.area = m.rect(0, 0, 277, 44);
    }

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
        int length = static_cast<int>(rows * 198 / count);
        int start = (v.appViewSelector ? 53 : 25) +
                    static_cast<int>(first) * (198 - length) / static_cast<int>(count - rows);
        if (!box(where.screen, m.x(705), m.y(v.appViewSelector ? 53 : 25), px(2), m.y(198), snow,
                 LV_OPA_10, px(1)) ||
            !box(where.screen, m.x(705), m.y(start), px(2), m.y(length), coral, LV_OPA_COVER,
                 px(1))) {
            return -1;
        }
    }
    return 0;
}
} // namespace

void orbitMenu(const UiView &v, ui::Page &page, ui::Custom &custom) {
    if (!page.item_count() || v.lineCount > 2 || v.code[0] || v.progress >= 0 || v.spinner ||
        page.art) {
        return;
    }
    switch (v.screen) {
    case Apps:
        if (!v.appViewSelector || v.appGrid) {
            return;
        }
        break;
    case SettingsSections:
        if (v.itemCount != 6 && v.itemCount != 7) {
            return;
        }
        break;
    case Choice:
#ifdef NBT_MACOS_PREVIEW
        if (v.itemCount == 12 && !strncmp(v.items[0], "apple design", 12)) {
            return;
        }
#endif
        break;
    case Settings:
    case LanguagePick:
    case Shortcuts:
    case ShortcutPick:
    case PairMethod:
    case Phones:
    case Tools:
        break;
    default:
        return;
    }
    auto key = hash_text(hash_value(kSeed, v.screen), v.title);
    for (size_t i = 0; i < v.lineCount; ++i) {
        key = hash_text(key, v.lines[i]);
    }
    if (v.appViewSelector) {
        key = hash_value(key, v.orbitPhase);
        for (size_t i = 0; i < v.appTiles; ++i) {
            key = hash_value(key, v.appIcons[i]);
        }
    }
    custom.key = hash_value(key, v.appPicked);
    custom.draw = drawMenu;
    custom.context = const_cast<UiView *>(&v);
    page.line_count = 0;
    page.aside = NULL;
    page.custom = &custom;
}
} // namespace gui
} // namespace nbt
