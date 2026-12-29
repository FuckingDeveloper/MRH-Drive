// SPDX-License-Identifier: MPL-2.0
bool dock(const Scene &p) {
    auto &s = p.s;
    const auto &v = p.v;
    const int centers[] = {251, 307, 363, 429, 484};
    int target = -1;
    for (int i = 0; i < 5; ++i) {
        if (v.dock[i] && v.dock[i] == v.focus + 1) {
            target = i;
        }
    }
    if (target >= 0) {
        lv_opa_t opacity = LV_OPA_COVER;
        auto at = cursor_place(s, 0x4d524844, p.bounds(centers[target] - 22, 211, 44, 44), p.x(135),
                               &opacity);
        auto *ring = box(p.screen, at.x1, at.y1, at.x2 - at.x1 + 1, at.y2 - at.y1 + 1, snow,
                         LV_OPA_10, p.y(15));
        if (!ring) {
            return false;
        }
        lv_obj_set_style_border_width(ring, ui::draw::px(1), 0);
        lv_obj_set_style_border_opa(ring, LV_OPA_70, 0);
        lv_obj_set_style_border_color(ring, lv_color_hex(snow), 0);
        lv_obj_set_style_opa(ring, opacity, 0);
        s.next.cursor.area = at;
        s.next.cursor.key = hash_value(hash_value(kSeed, at.x1), opacity);
    } else {
        cursor_gone(s);
    }
    for (int i = 0; i < 5; ++i) {
        int cx = centers[i];
        if (v.dock[i] && v.dock[i] <= v.appTiles) {
            if (!p.tile(v.dock[i] - 1, cx)) {
                return false;
            }
        } else {
            s.target(p.bounds(cx - 26, 208, 52, 50), Hit::kTab, 1);
            auto *slot = box(p.screen, p.x(cx - 12), p.y(221), p.x(24), p.y(24), snow, LV_OPA_10,
                             p.y(i < 3 ? 7 : 12));
            if (!slot) {
                return false;
            }
            lv_obj_set_style_border_width(slot, 1, 0);
            lv_obj_set_style_border_color(slot, lv_color_hex(snow), 0);
            lv_obj_set_style_border_opa(slot, LV_OPA_30, 0);
            if (!box(p.screen, p.x(cx - (i < 3 ? 5 : 0)), p.y(233), p.x(5), ui::draw::px(1), snow,
                     LV_OPA_40, 0) ||
                !box(p.screen, p.x(cx), p.y(227), ui::draw::px(1), p.y(6), snow, LV_OPA_40, 0)) {
                return false;
            }
            if (i < 3 &&
                (!box(p.screen, p.x(cx), p.y(233), p.x(5), ui::draw::px(1), snow, LV_OPA_40, 0) ||
                 !box(p.screen, p.x(cx), p.y(233), ui::draw::px(1), p.y(6), snow, LV_OPA_40, 0))) {
                return false;
            }
        }
    }
    return true;
}

bool lights(const Scene &p, const lv_image_dsc_t &scene) {
    if (tone(p.v)) {
        auto region = p.bounds(543, 34, 108, 108);
        auto *image = planetImage(scene, region, tone(p.v));
        if (image) {
            auto *planet = lv_image_create(p.screen);
            if (!planet) {
                return false;
            }
            lv_image_set_src(planet, image);
            lv_obj_set_pos(planet, region.x1, region.y1);
        }
    }
    // A small glint follows the luminous edge of the road. No frame texture copies.
    int phase = p.v.orbitPhase;
    if (phase == 0 || phase >= 136) {
        return true;
    }
    int x = 391 + phase * 119 / 136;
    int y = 201 - phase * 89 / 136;
    int fade = phase < 24 ? phase : phase > 112 ? 136 - phase : 24;
    for (int k = 4; k > 0; --k) {
        int shift = k * 2;
        if (!box(p.screen, p.x(x - 2 - shift), p.y(y - 2 + (shift * 3) / 4), p.x(4), p.y(4),
                 0xff8a82, static_cast<lv_opa_t>(fade * (5 - k) / 2), LV_RADIUS_CIRCLE)) {
            return false;
        }
    }
    for (int radius : {8, 4, 2, 1}) {
        auto *glow = box(p.screen, p.x(x - radius), p.y(y - radius), p.x(2 * radius),
                         p.y(2 * radius), radius > 1 ? 0xff5847 : 0xffefe1,
                         static_cast<lv_opa_t>(fade * 9 / radius), LV_RADIUS_CIRCLE);
        if (!glow) {
            return false;
        }
    }
    return true;
}
