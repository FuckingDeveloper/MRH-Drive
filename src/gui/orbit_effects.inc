// SPDX-License-Identifier: MPL-2.0
// No icon or placeholder if the source is absent. Temperature is in Celsius.
bool conditions(const Scene &p) {
    const auto &weather = p.v.weather;
    if (weather.kind == Weather::NoWeather) {
        return true;
    }
    const auto opacity = static_cast<lv_opa_t>(255 - p.v.orbitFade);
    auto dot = [&](int x, int y, int r, unsigned color) {
        return box(p.screen, p.x(x - r), p.y(y - r), p.y(r * 2), p.y(r * 2), color, opacity,
                   LV_RADIUS_CIRCLE);
    };
    if (weather.kind == Weather::Clear) {
        if (!dot(33, 21, 6, 0xffc362)) {
            return false;
        }
        const int rays[][2] = {{0, -10}, {7, -7}, {10, 0},  {7, 7},
                               {0, 10},  {-7, 7}, {-10, 0}, {-7, -7}};
        for (const auto &ray : rays) {
            if (!dot(33 + ray[0], 21 + ray[1], 1, 0xffdb91)) {
                return false;
            }
        }
    } else {
        if (!dot(27, 20, 5, 0xc3d7fa) || !dot(38, 19, 6, 0xc3d7fa) ||
            !box(p.screen, p.x(27), p.y(17), p.x(11), p.y(8), 0xc3d7fa, opacity, 0) ||
            !dot(32, 17, 7, snow)) {
            return false;
        }
        const bool rain = weather.kind == Weather::Rain;
        for (int i = 0; i < 3; ++i) {
            const int y = i == 1 ? 29 : 27;
            if (!box(p.screen, p.x(26 + i * 6), p.y(y), p.y(2), p.y(rain ? 4 : 2),
                     rain ? 0x7bbaff : snow, opacity, LV_RADIUS_CIRCLE)) {
                return false;
            }
        }
    }
    char number[16];
    snprintf(number, sizeof(number), "%d°", weather.celsius);
    const auto *font = p.s.fonts.item;
    const auto top = p.y(21) - lv_font_get_line_height(font) / 2;
    auto *value = label(p.screen, number, font, snow, p.x(51), top, p.x(62));
    if (!value) {
        return false;
    }
    lv_obj_set_style_text_opa(value, opacity, 0);
    return true;
}

bool dock(const Scene &p, const OrbitDock &layout) {
    auto &s = p.s;
    const auto &v = p.v;
    int target = -1;
    for (int i = 0; i < layout.count; ++i) {
        if (v.dock[i] && v.dock[i] == v.focus + 1) {
            target = i;
        }
    }
    if (target >= 0) {
        lv_opa_t opacity = LV_OPA_COVER;
        auto at = cursor_place(s, 0x4d524844, p.bounds(layout.center(target) - 22, 211, 44, 44),
                               p.x(135), &opacity);
        auto *ring = box(p.screen, at.x1, at.y1, at.x2 - at.x1 + 1, at.y2 - at.y1 + 1, coral,
                         LV_OPA_10, p.y(15));
        if (!ring) {
            return false;
        }
        lv_obj_set_style_border_width(ring, ui::draw::px(1), 0);
        lv_obj_set_style_border_opa(ring, LV_OPA_70, 0);
        lv_obj_set_style_border_color(ring, lv_color_hex(coral), 0);
        lv_obj_set_style_opa(ring, opacity, 0);
        s.next.cursor.area = at;
        s.next.cursor.key = hash_value(hash_value(kSeed, at.x1), opacity);
    } else {
        cursor_gone(s);
    }
    for (int i = 0; i < layout.count; ++i) {
        const int cx = layout.center(i);
        if (v.dock[i] && v.dock[i] <= v.appTiles) {
            if (!p.tile(v.dock[i] - 1, cx)) {
                return false;
            }
        } else {
            s.target(p.bounds(cx - 26, 208, 52, 50), Hit::kTab, 1);
            auto *slot =
                box(p.screen, p.x(cx - 12), p.y(221), p.x(24), p.y(24), snow, LV_OPA_10, p.y(7));
            if (!slot) {
                return false;
            }
            lv_obj_set_style_border_width(slot, 1, 0);
            lv_obj_set_style_border_color(slot, lv_color_hex(snow), 0);
            lv_obj_set_style_border_opa(slot, LV_OPA_30, 0);
            if (!box(p.screen, p.x(cx - 5), p.y(233), p.x(10), ui::draw::px(1), snow, LV_OPA_40,
                     0) ||
                !box(p.screen, p.x(cx), p.y(228), ui::draw::px(1), p.y(10), snow, LV_OPA_40, 0)) {
                return false;
            }
        }
    }
    return true;
}
