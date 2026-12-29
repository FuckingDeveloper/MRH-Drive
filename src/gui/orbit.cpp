// SPDX-License-Identifier: MPL-2.0
// Shared full-panel launcher. The pinned kit still owns the frame, dialogs,
// motion clock, hit ordering and dirty rectangles on both platforms.
#include "nbt/gui/orbit.hpp"
#include "nbt/gui/app_icons.hpp"
#include "nbt/gui/orbit_layout.hpp"
#include "nbt/gui/text.hpp"
#include "nbt/ui/draw.hpp"
#include "page_state.hpp"
#include <stdio.h>

namespace nbt {
namespace gui {
namespace {
using namespace ui::page;
using ui::Hit;
using ui::draw::box;
using ui::draw::label;
using ui::draw::text_width;
const unsigned coral = 0xff9078, snow = 0xf6f5ff;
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
    static int aboveBaseline(const lv_font_t *font) {
        return lv_font_get_line_height(font) - font->base_line;
    }
    bool title(lv_area_t &heading, lv_area_t &status) const {
        // Keep the right column clear of the dock even with both recent apps.
        const int left = x(536), right = x(696), room = right - left;
        const bool app = v.focus < v.appTiles;
        const bool hasStatus = app && v.lineCount && v.appControls[0] && v.lines[0][0];
        const char *name = v.items[v.focus];
        const auto *font = s.fonts.line;
        const int length = text_width(name, font), height = lv_font_get_line_height(font);
        const int top = y(hasStatus ? 223 : 233) - height / 2;
        heading = area(left, top, room, height);
        status = none();
        auto *clip = box(screen, left, top, room, height, 0, LV_OPA_TRANSP, 0);
        if (!clip) {
            return false;
        }
        lv_obj_set_scrollable(clip, false);
        s.name_overflows = length > room && app;
        const int shift =
            s.name_overflows ? (length - room) * static_cast<int>(s.p->name_tick % 41) / 40 : 0;
        auto *title =
            label(clip, name, font, snow, -shift, 0, s.name_overflows ? length + 1 : room);
        if (!title) {
            return false;
        }
        if (!s.name_overflows) {
            lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_RIGHT, 0);
        }
        int start = right - (length > x(96) ? length : x(96));
        if (hasStatus) {
            const int limit = room - x(12), cy = y(243);
            const int noteWidth = text_width(v.lines[0], font);
            const int dot = right - (noteWidth < limit ? noteWidth : limit) - x(10);
            if (dot - x(2) < start) {
                start = dot - x(2);
            }
            const unsigned ink = v.appPicked ? 0xffbe55 : v.appActive[v.focus] ? 0x62efc9 : coral;
            auto *note =
                label(screen, v.lines[0], font, 0xaaaaba, right - limit, cy - height / 2, limit);
            if (!note || !box(screen, dot - x(2), cy - y(2), x(4), y(4), ink, LV_OPA_COVER,
                              LV_RADIUS_CIRCLE)) {
                return false;
            }
            lv_obj_set_style_text_align(note, LV_TEXT_ALIGN_RIGHT, 0);
            status = area(left, cy - height / 2, room, height);
        }
        if (app) {
            const int hitLeft = start - x(10) < left ? left : start - x(10);
            s.target(area(hitLeft, y(208), right + x(10) - hitLeft, y(50)), Hit::kSlot, v.focus);
        }
        return true;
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
            const int size = y(selected ? 33 : 28) * 256 - (selected ? y(4) * v.orbitPress : 0);
            lv_image_set_scale(img, static_cast<uint32_t>(size) / icon->header.w);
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
        const bool miles = v.night.value[NightOptions::Units] != 0;
        char digits[12] = "--";
        if (car.hasSpeed) {
            snprintf(digits, sizeof(digits), "%u",
                     miles ? (car.speed * 1000000u + 804672u) / 1609344u : car.speed);
        }
        const auto *font = s.fonts.title;
        const auto *small = s.fonts.line;
        const char *units = miles ? "mph" : currentLanguage() == model::LangRu ? "км/ч" : "km/h";
        const int top = y(233) - lv_font_get_line_height(font) / 2;
        const int baseline = top + aboveBaseline(font);
        // Keep units and gear still when the speed crosses 9 or 99.
        const int right = x(8) + text_width("888", font);
        const int after = right + x(6), unit = text_width(units, small);
        const int dot = after + unit + x(13);
        auto *speed = label(screen, digits, font, car.hasSpeed ? snow : 0x92909f, 0, top, right);
        if (!speed) {
            return false;
        }
        lv_obj_set_style_text_align(speed, LV_TEXT_ALIGN_RIGHT, 0);
        return label(screen, units, small, 0xaeaebc, after, baseline - aboveBaseline(small),
                     unit + 1) &&
               (v.night.value[NightOptions::Gear] ||
                (box(screen, dot, y(232), x(3), y(3), 0x686976, LV_OPA_COVER, LV_RADIUS_CIRCLE) &&
                 label(screen, gearLabel(car.gear), s.fonts.item, car.gear ? 0xd5d5e0 : 0x92909f,
                       dot + x(15), baseline - aboveBaseline(s.fonts.item), x(43))));
    }
};

#include "orbit_effects.inc"

uint32_t telemetryKey(const Telemetry &car) {
    auto key = hash_value(kSeed, car.speed);
    key = hash_value(key, car.gear);
    return hash_value(key, car.hasSpeed);
}

uint32_t dockKey(const UiView &v) {
    uint32_t key = hash_value(hash_value(kSeed, v.focus), v.orbitPress);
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
    // Dock::slots packs valid recent entries after the three pin positions.
    unsigned recent = 0;
    while (recent < 2 && v.dock[3 + recent] && v.dock[3 + recent] <= v.appTiles) {
        ++recent;
    }
    const OrbitDock layout(static_cast<int>(recent));
    const bool hidden = v.orbitIdle && !v.orbitFade;
    auto *texture = orbitTexture(static_cast<unsigned>(width), static_cast<unsigned>(height),
                                 hidden ? IdleArt : HomeArt, hidden ? 0 : recent);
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
    const auto road = panel.bounds(98, 50, 418, 154);
    if (!drawRoad(where.screen, *texture, road, v) || !panel.instruments()) {
        return -1;
    }
    auto &d = s.next;
    d.layout = hash_value(d.layout, v.orbitIdle);
    d.lines.area = d.custom.area = none();
    d.rows = 5;
    d.first = 0;
    d.list = area(0, 0, width, height);
    d.row[1].area = road;
    d.row[1].key = hash_value(hash_value(kSeed, v.orbitPhase), v.brakeLight);
    d.row[3].area = panel.bounds(0, 210, 205, 46);
    d.row[3].key = hash_value(telemetryKey(v.telemetry), v.night);
    s.row_height = height;
    s.rows_in_sight = 1;
    if (hidden) {
        cursor_gone(s);
        d.header.area = d.row[0].area = d.row[2].area = d.row[4].area = none();
        return 0;
    }
    if (!conditions(panel) || !dock(panel, layout) || !panel.title(d.row[0].area, d.row[4].area) ||
        !panel.button(657, false) || !panel.button(693, true)) {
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
    if (v.orbitIdle) {
        s.target_count = 0;
    }
    if (v.orbitFade) {
        // If a scratch buffer is unavailable, keep the page usable and snap at the end.
        (void)fadeOrbitControls(where.screen, *texture, v.orbitFade);
    }
    d.layout = hash_value(d.layout, v.orbitFade);
    d.header.area = panel.bounds(550, 0, 170, 39);
    d.custom.area = panel.bounds(15, 4, 108, 36);
    d.custom.key = hash_value(hash_value(kSeed, v.weather.kind), v.weather.celsius);
    // Scrolling the name leaves the status line below it untouched.
    d.row[0].key = hash_value(hash_text(kSeed, v.items[v.focus]), s.p->name_tick);
    d.row[4].key = titleKey(v);
    // Always include the largest dock to erase vacated glass and icons on shrink.
    d.row[2].area = panel.bounds(205, 196, 323, 74);
    d.row[2].key = dockKey(v);
    return 0;
}
} // namespace

void orbitPage(const UiView &v, ui::Page &page, ui::Custom &custom) {
    custom.context = const_cast<UiView *>(&v);
    custom.draw = draw;
    const auto controls =
        hash_value(v.orbitIdle && !v.orbitFade ? kSeed : titleKey(v), v.orbitFade);
    custom.key = hash_value(hash_value(hash_value(hash_value(controls, v.night), v.orbitIdle),
                                       telemetryKey(v.telemetry)),
                            v.orbitPhase);
    custom.key = hash_value(hash_value(hash_value(custom.key, v.weather.kind), v.weather.celsius),
                            v.brakeLight);
    page.line_count = 0;
    page.aside = NULL;
    page.custom = &custom;
}
} // namespace gui
} // namespace nbt
