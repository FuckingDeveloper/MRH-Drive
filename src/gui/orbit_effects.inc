// SPDX-License-Identifier: MPL-2.0
// The kit's box borders are square on some LVGL builds. Rasterise a single
// round-ended stroke into a reusable alpha mask, only on size or icon changes.
// Paths use a 48-unit square. Stroke samples use eighths of a physical pixel.
struct WeatherInk {
    lv_image_dsc_t image;
    uint8_t alpha[64 * 64];
    int size;
    Weather::Kind previous;

    void dot(int x, int y) {
        const int radius = (size + 2) / 4;
        const int reach = (radius + 11) / 8;
        const int outer = (radius + 4) * (radius + 4);
        for (int j = y / 8 - reach; j <= y / 8 + reach; ++j) {
            for (int i = x / 8 - reach; i <= x / 8 + reach; ++i) {
                if (i < 0 || j < 0 || i >= size || j >= size) {
                    continue;
                }
                const int dx = i * 8 + 4 - x, dy = j * 8 + 4 - y;
                const int coverage = (outer - dx * dx - dy * dy) * 255 / (16 * radius);
                auto &a = alpha[j * image.header.stride + i];
                if (coverage > a) {
                    a = static_cast<uint8_t>(coverage < 255 ? coverage : 255);
                }
            }
        }
    }

    template <size_t N> void path(const int (&xy)[N]) {
        static_assert(!(N % 2), "weather path");
        int x = xy[0] * size / 6, y = xy[1] * size / 6;
        for (size_t i = 2; i < N; i += 2) {
            const int dx = xy[i] * size / 6 - x, dy = xy[i + 1] * size / 6 - y;
            const int steps = (dx < 0 ? -dx : dx) / 2 + (dy < 0 ? -dy : dy) / 2 + 1;
            for (int j = 0; j <= steps; ++j) {
                dot(x + j * dx / steps, y + j * dy / steps);
            }
            x += dx;
            y += dy;
        }
    }

    void symbol(Weather::Kind kind) {
        if (kind == Weather::NoWeather) {
            // Small droplet to the left of the precipitation probability.
            path({12, 10, 5,  21, 3,  26, 3,  31, 5,  35, 8,  37, 12,
                  38, 16, 37, 19, 35, 21, 31, 21, 26, 19, 21, 12, 10});
        } else if (kind == Weather::Clear) {
            path({24, 13, 28, 14, 32, 16, 34, 20, 35, 24, 34, 28, 32, 32, 28, 34, 24,
                  35, 20, 34, 16, 32, 14, 28, 13, 24, 14, 20, 16, 16, 20, 14, 24, 13});
            path({24, 3, 24, 7});
            path({24, 41, 24, 45});
            path({3, 24, 7, 24});
            path({41, 24, 45, 24});
            path({9, 9, 12, 12});
            path({36, 36, 39, 39});
            path({9, 39, 12, 36});
            path({36, 12, 39, 9});
        } else if (kind == Weather::Moon) {
            path({20, 5,  14, 7,  9,  11, 6,  16, 5,  22, 6,  29, 9,  35,
                  14, 40, 20, 43, 27, 43, 33, 41, 38, 37, 42, 31, 43, 28,
                  37, 30, 31, 30, 25, 28, 20, 24, 17, 18, 17, 11, 20, 5});
        } else if (kind == Weather::Fog) {
            path({8, 14, 40, 14});
            path({3, 24, 34, 24});
            path({14, 34, 44, 34});
        } else {
            path({12, 32, 8,  31, 5,  29, 3,  25, 3,  21, 4,  18, 7,  15,
                  12, 14, 14, 10, 18, 6,  24, 4,  29, 4,  34, 6,  38, 10,
                  39, 16, 43, 18, 45, 22, 45, 26, 43, 30, 39, 32, 12, 32});
            if (kind == Weather::Rain) {
                path({16, 38, 13, 44});
                path({25, 38, 22, 44});
                path({34, 38, 31, 44});
            } else if (kind == Weather::Storm) {
                path({28, 25, 20, 37, 28, 37, 23, 46});
            } else if (kind == Weather::Snow) {
                path({12, 40, 12, 41});
                path({24, 43, 24, 44});
                path({36, 40, 36, 41});
            }
        }
    }
    bool draw(const Scene &p, int x, Weather::Kind kind, lv_opa_t opacity) {
        const int side = p.y(24);
        if (side < 16 || side > 64) {
            return true;
        }
        if (side != size || previous != kind) {
            size = side;
            previous = kind;
            image.header.magic = LV_IMAGE_HEADER_MAGIC;
            image.header.cf = LV_COLOR_FORMAT_A8;
            image.header.w = image.header.h = static_cast<uint16_t>(size);
            image.header.stride = static_cast<uint16_t>((size + 3) & ~3);
            image.data_size = static_cast<uint32_t>(size * image.header.stride);
            image.data = alpha;
            memset(alpha, 0, sizeof(alpha));
            symbol(kind);
        }
        auto *img = lv_image_create(p.screen);
        if (!img) {
            return false;
        }
        lv_image_set_src(img, &image);
        lv_obj_set_pos(img, p.x(x), p.y(kind == Weather::Cloud ? 12 : 9));
        lv_obj_set_style_image_recolor(
            img, lv_color_hex(kind == Weather::NoWeather ? 0xaaaec3 : snow), 0);
        lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
        lv_obj_set_style_image_opa(img, opacity, 0);
        return true;
    }
};

bool conditions(const Scene &p) {
    const auto &weather = p.v.weather;
    if (weather.kind == Weather::NoWeather) {
        return true;
    }
    static WeatherInk icon, droplet;
    const auto opacity = static_cast<lv_opa_t>(255 - p.v.orbitFade);
    const bool bare = weather.kind == Weather::Outside;
    if (!bare && !icon.draw(p, 18, weather.kind, opacity)) {
        return false;
    }
    char number[16];
    snprintf(number, sizeof(number), "%d°", weather.celsius);
    const auto *font = p.s.fonts.item;
    const int left = bare ? 20 : 49;
    const int cy = p.y(21);
    auto *value = label(p.screen, number, font, snow, p.x(left),
                        cy - lv_font_get_line_height(font) / 2, p.x(62));
    if (!value) {
        return false;
    }
    lv_obj_set_style_text_opa(value, opacity, 0);
    if (bare || !weather.probability || weather.probability > 100) {
        return true;
    }
    const int drop = left + (text_width(number, font) * 720 + p.w / 2) / p.w + 13;
    if (!droplet.draw(p, drop, Weather::NoWeather, opacity)) {
        return false;
    }
    snprintf(number, sizeof(number), "%u%%", weather.probability);
    const auto *small = p.s.fonts.line;
    auto *chance = label(p.screen, number, small, 0xc0c3d6, p.x(drop + 16),
                         cy - lv_font_get_line_height(small) / 2, p.x(61));
    if (!chance) {
        return false;
    }
    lv_obj_set_style_text_opa(chance, opacity, 0);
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
