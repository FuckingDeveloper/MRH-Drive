// SPDX-License-Identifier: MPL-2.0
// Shared full-panel launcher. The pinned kit still owns the frame, dialogs,
// motion clock, hit ordering and dirty rectangles on both platforms.
#include "nbt/gui/orbit.hpp"
#include "nbt/gui/app_icons.hpp"
#include "nbt/gui/text.hpp"
#include "nbt/ui/draw.hpp"
#include "page_state.hpp"
#include <initializer_list>
#include <stdio.h>
#include <string.h>

namespace nbt {
namespace gui {
namespace {
using namespace ui::page;
using ui::Hit;
using ui::draw::box;
using ui::draw::label;
using ui::draw::text_width;
const unsigned coral = 0xff9078, snow = 0xf6f5ff;
unsigned tone(const UiView &v) {
    if (v.focus >= v.appTiles) {
        return 0;
    }
    static const char *const names[] = {"Android Auto", "Diagnostics", "Gauges", "Music", "Test"};
    for (unsigned i = 0; i < 5; ++i) {
        if (!strcmp(v.items[v.focus], names[i])) {
            return i;
        }
    }
    return hash_text(kSeed, v.items[v.focus]) % 6;
}
unsigned accent(const UiView &v) {
    static const unsigned inks[] = {coral, 0x6ffada, 0x81bfff, 0xff80ae, 0xb896ff, 0xd7ff85};
    return inks[tone(v)];
}
struct Scene {
    ui::PageRenderer::State &s;
    lv_obj_t *screen;
    const UiView &v;
    int w, h;

    int x(int u) const {
        return (u * w + 360) / 720;
    }
    int y(int u) const {
        return (u * h + 135) / 270;
    }
    lv_area_t bounds(int l, int t, int width, int height) const {
        return area(x(l), y(t), x(l + width) - x(l), y(t + height) - y(t));
    }
    bool caption(const char *text, const lv_font_t *font, int left, int cy, int width, unsigned ink,
                 bool center = false) const {
        auto *l = label(screen, text, font, ink, x(left), y(cy) - lv_font_get_line_height(font) / 2,
                        x(width));
        if (l && center) {
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        }
        return l != NULL;
    }
    bool title() const {
        const char *name = v.items[v.focus];
        int room = x(196);
        const lv_font_t *font = s.fonts.title;
        if (text_width(name, font) > room) {
            font = s.fonts.item;
        }
        const int length = text_width(name, font), height = lv_font_get_line_height(font);
        auto *clip = box(screen, x(28), y(110) - height / 2, room, height, 0, LV_OPA_TRANSP, 0);
        if (!clip) {
            return false;
        }
        lv_obj_set_scrollable(clip, false);
        s.name_overflows = length > room && v.focus < v.appTiles;
        const int shift =
            s.name_overflows ? (length - room) * static_cast<int>(s.p->name_tick % 41) / 40 : 0;
        if (!label(clip, name, font, snow, -shift, 0, s.name_overflows ? length + 1 : room)) {
            return false;
        }
        if (v.focus >= v.appTiles) {
            return true;
        }
        s.target(bounds(20, 88, 204, 62), Hit::kSlot, v.focus);
        const bool active = v.appActive[v.focus];
        const char *note = v.lineCount && v.appControls[0] ? v.lines[0] : "";
        if (!note[0]) {
            return box(screen, x(29), y(139), x(36), y(2), active ? 0x63efd0 : coral, LV_OPA_COVER,
                       y(1)) != NULL;
        }
        if (!box(screen, x(29), y(137), x(6), y(6),
                 v.appPicked ? 0xffbe55
                 : active    ? 0x63efd0
                             : coral,
                 LV_OPA_COVER, LV_RADIUS_CIRCLE)) {
            return false;
        }
        return caption(note, s.fonts.line, 41, 140, 183, 0xd4d3e2);
    }
    bool button(int cx, bool gear) const {
        const size_t slot = gear ? s.p->gear_slot() : s.p->tabs_slot();
        s.target(bounds(cx - 16, 5, 32, 32), gear ? Hit::kSlot : Hit::kTab, gear ? slot : 1);
        if (s.p->focus != slot) {
            return true;
        }
        auto *b = box(screen, x(cx - 14), y(7), x(28), y(28), coral, LV_OPA_30, LV_RADIUS_CIRCLE);
        if (!b) {
            return false;
        }
        lv_obj_set_style_border_width(b, ui::draw::px(1), 0);
        lv_obj_set_style_border_color(b, lv_color_hex(coral), 0);
        return true;
    }
    bool tile(size_t index, int cx) const {
        s.target(bounds(cx - 26, 208, 52, 50), Hit::kSlot, index);
        const bool selected = v.focus == index;
        const auto *icon = appIconImage(v.appIcons[index], true);
        if (icon && icon->header.w) {
            auto *img = lv_image_create(screen);
            if (!img) {
                return false;
            }
            lv_image_set_src(img, icon);
            lv_obj_set_pos(img, x(cx) - int(icon->header.w) / 2, y(233) - int(icon->header.h) / 2);
            lv_image_set_scale(img,
                               static_cast<uint32_t>(y(selected ? 33 : 28) * 256 / icon->header.w));
            lv_obj_set_style_image_opa(img, selected ? LV_OPA_COVER : LV_OPA_80, 0);
        } else {
            unsigned char initial = static_cast<unsigned char>(v.items[index][0]);
            if (initial >= 'a' && initial <= 'z') {
                initial -= 32;
            }
            char letter[] = {static_cast<char>(initial >= 32 && initial < 127 ? initial : '?'), 0};
            if (!box(screen, x(cx - 15), y(218), x(30), y(30), 0x424256, LV_OPA_COVER, y(8)) ||
                !caption(letter, s.fonts.item, cx - 15, 233, 30, snow, true)) {
                return false;
            }
        }
        return !v.appActive[index] || box(screen, x(cx + 13), y(214), x(5), y(5), 0x62efc9,
                                          LV_OPA_COVER, LV_RADIUS_CIRCLE);
    }
    bool instruments() const {
        const auto &car = v.telemetry;
        char digits[12] = "--";
        if (car.hasSpeed) {
            snprintf(digits, sizeof(digits), "%u", car.speed);
        }
        const lv_font_t *font = car.hasSpeed ? s.fonts.code : s.fonts.title;
        if (text_width(digits, font) > x(90)) {
            font = s.fonts.title;
        }
        auto *speed = label(screen, digits, font, car.hasSpeed ? snow : 0x92909f, x(12),
                            y(232) - lv_font_get_line_height(font) / 2, x(91));
        if (!speed) {
            return false;
        }
        lv_obj_set_style_text_align(speed, LV_TEXT_ALIGN_RIGHT, 0);
        if (!caption(currentLanguage() == model::LangRu ? "км/ч" : "km/h", s.fonts.line, 109,
                     car.simulated ? 241 : 233, 48, 0xbfbfce)) {
            return false;
        }
        if (car.simulated && !caption(currentLanguage() == model::LangRu ? "ДЕМО" : "DEMO",
                                      s.fonts.line, 109, 222, 53, coral)) {
            return false;
        }
        if (!box(screen, x(163), y(219), ui::draw::px(1), y(27), 0xffffff, LV_OPA_30, 0)) {
            return false;
        }
        return caption(gearLabel(car.gear), s.fonts.item, 166, 233, 45, car.gear ? snow : 0x92909f,
                       true);
    }
    bool position() const {
        char at[8], total[8];
        if (v.focus >= v.appTiles) {
            return caption(v.items[v.focus], s.fonts.item, 525, 162, 144, snow, true);
        }
        snprintf(at, sizeof(at), "%02u", static_cast<unsigned>(v.focus + 1));
        snprintf(total, sizeof(total), "/ %02u", static_cast<unsigned>(v.appTiles));
        if (!caption(at, s.fonts.title, 546, 157, 53, snow, true) ||
            !caption(total, s.fonts.line, 602, 159, 57, 0xbab9cd)) {
            return false;
        }
        const int step = 118 / static_cast<int>(v.appTiles);
        for (size_t i = 0; i < v.appTiles; ++i) {
            const int start = 597 - int(v.appTiles) * step / 2 + int(i) * step;
            if (!box(screen, x(start + 1), y(181), x(step - 2), y(3),
                     i == v.focus ? accent(v) : 0x625e76, LV_OPA_COVER, y(2))) {
                return false;
            }
        }
        return true;
    }
};

#include "orbit_effects.inc"

uint32_t telemetryKey(const Telemetry &car) {
    auto key = hash_value(kSeed, car.speed);
    key = hash_value(key, car.gear);
    key = hash_value(key, car.hasSpeed);
    return hash_value(key, car.simulated);
}

uint32_t dockKey(const UiView &v) {
    uint32_t key = hash_value(kSeed, v.focus);
    key = hash_value(key, v.appPicked);
    for (auto id : v.dock) {
        key = hash_value(key, id);
    }
    for (size_t i = 0; i < v.appTiles; ++i) {
        key = hash_text(key, v.items[i]);
        key = hash_value(key, v.appActive[i]);
        key = hash_value(key, v.appIcons[i]);
    }
    return key;
}

uint32_t titleKey(const UiView &v) {
    uint32_t key = hash_text(dockKey(v), v.items[v.focus]);
    key = hash_text(key, v.lineCount ? v.lines[0] : NULL);
    return hash_text(key, v.appControls);
}

int draw(void *context, const ui::DrawContext &where) {
    auto &s = *static_cast<ui::PageRenderer::State *>(where.kit);
    const auto &v = *static_cast<const UiView *>(context);
    const int width = where.right + where.left, height = where.bottom + where.left;
    orbitDialog(s);
    Scene panel{s, where.screen, v, width, height};
    auto *texture = orbitTexture(static_cast<unsigned>(width), static_cast<unsigned>(height));
    if (!texture) {
        return -1;
    }
    lv_obj_clean(where.screen);
    s.target_count = 0;
    s.custom_context = NULL;
    auto *bg = lv_image_create(where.screen);
    if (!bg) {
        return -1;
    }
    lv_image_set_src(bg, texture);
    if (!drive(panel, *texture) || !dock(panel)) {
        return -1;
    }
    if (!panel.instruments() || !panel.title() || !panel.position() || !panel.button(657, false) ||
        !panel.button(693, true)) {
        return -1;
    }
    if (v.busy && !box(where.screen, panel.x(567), panel.y(19), panel.x(23), panel.y(3), coral,
                       LV_OPA_COVER, panel.y(2))) {
        return -1;
    }
    const auto link = s.p->header.link;
    if ((link == ui::kLinkUsb || link == ui::kLinkWifi) &&
        link_icon(s.colors, where.screen, link, panel.x(602), panel.y(7), panel.y(28))) {
        return -1;
    }
    auto &d = s.next;
    d.header.area = panel.bounds(550, 0, 170, 39);
    d.lines.area = d.custom.area = none();
    d.rows = 5;
    d.first = 0;
    d.list = area(0, 0, width, height);
    d.row[0].area = panel.bounds(16, 74, 218, 101);
    d.row[0].key = hash_value(titleKey(v), s.p->name_tick);
    d.row[1].area = panel.bounds(519, 32, 157, 165);
    d.row[1].key = hash_text(hash_value(hash_value(kSeed, v.focus), tone(v)), v.items[v.focus]);
    d.row[1].key = planetKey(d.row[1].key, v);
    d.row[4].area = roadBounds(panel);
    d.row[4].key = hash_value(kSeed, v.orbitPhase);
    d.row[2].area = panel.bounds(205, 196, 323, 74);
    d.row[2].key = dockKey(v);
    d.row[3].area = panel.bounds(0, 193, 213, 77);
    d.row[3].key = telemetryKey(v.telemetry);
    s.row_height = height;
    s.rows_in_sight = 1;
    return 0;
}
} // namespace

unsigned orbitTone(const UiView &v) {
    return tone(v);
}

void orbitPage(const UiView &v, ui::Page &page, ui::Custom &custom) {
    custom.context = const_cast<UiView *>(&v);
    custom.draw = draw;
    custom.key =
        planetKey(hash_value(hash_value(titleKey(v), telemetryKey(v.telemetry)), v.orbitPhase), v);
    page.line_count = 0;
    page.aside = NULL;
    page.custom = &custom;
}
} // namespace gui
} // namespace nbt
