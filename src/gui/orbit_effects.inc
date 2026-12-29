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

uint32_t planetKey(uint32_t key, const UiView &v) {
    for (auto weight : v.planet.mix) {
        key = hash_value(key, weight);
    }
    return hash_value(key, v.planet.arc);
}

lv_area_t roadBounds(const Scene &p) {
    return p.bounds(98, 50, 418, 154);
}

bool layer(const Scene &p, const lv_area_t &region, const lv_image_dsc_t *image) {
    if (!image) {
        return true; // Static backdrop remains available under memory pressure.
    }
    auto *object = lv_image_create(p.screen);
    if (!object) {
        return false;
    }
    lv_image_set_src(object, image);
    lv_obj_set_pos(object, region.x1, region.y1);
    return true;
}

bool drive(const Scene &p, const lv_image_dsc_t &scene) {
    auto region = roadBounds(p);
    if (!layer(p, region, roadImage(scene, region, p.v.orbitPhase))) {
        return false;
    }
    if (tone(p.v) || p.v.planet.arc) {
        region = p.bounds(543, 34, 108, 108);
        return layer(p, region, planetImage(scene, region, tone(p.v), p.v.planet));
    }
    return true;
}
