// SPDX-License-Identifier: MPL-2.0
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

lv_area_t roadBounds(const Scene &p) {
    return p.bounds(98, 50, 418, 154);
}

bool drive(const Scene &p, const lv_image_dsc_t &scene) {
    const auto region = roadBounds(p);
    const auto *image = roadImage(scene, region, p.v.orbitPhase);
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
