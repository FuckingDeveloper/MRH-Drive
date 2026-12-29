// SPDX-License-Identifier: MPL-2.0
#include "home.hpp"
#include "menus.hpp"
#include "nbt/ui/draw.hpp"
#include "themes.hpp"
namespace nbt {
namespace ui {
const Palette &originalPalette(Theme theme);
namespace page {
static const Palette &samplePalette(size_t i) {
    return i < preview::Designs ? preview::colors(static_cast<preview::Design>(i))
                                : originalPalette(i == 10   ? kThemeMini
                                                  : i == 11 ? kThemeSupra
                                                            : kThemeBmw);
}

static bool placeImage(lv_obj_t *parent, const lv_image_dsc_t *img, int x, int y) {
    auto *tile = lv_image_create(parent);
    if (!tile) {
        return false;
    }
    lv_image_set_src(tile, img);
    lv_obj_set_pos(tile, x, y);
    return true;
}

bool themeSample(lv_obj_t *parent, size_t index, int x, int y, int w, int h) {
    if (const auto *img = preview::thumbnail(static_cast<int>(index), w, h)) {
        return placeImage(parent, img, x, y);
    }
    // Stock themes have no artwork. Show their actual panel and focus colours.
    const auto &p = samplePalette(index);
    return draw::box(parent, x, y, w, h, p.panel, LV_OPA_COVER, h / 8) &&
           draw::box(parent, x + w / 12, y + h / 5, w * 5 / 6, h / 4, p.highlight, LV_OPA_COVER,
                     1) &&
           draw::box(parent, x + w / 12, y + h / 5, w / 18, h / 4, p.accent, LV_OPA_COVER, 1) &&
           draw::box(parent, x + w / 12, y + h * 2 / 3, w / 2, h / 10, p.muted, LV_OPA_COVER, 1);
}

int swatches(PageRenderer::State &s, lv_obj_t *parent, int left, int top, int width, int height) {
    using draw::px;
    const auto &p = *s.p;
    const int gap = px(6), w = (width - 3 * gap) / 4, h = (height - 2 * gap) / 3;
    auto &d = s.next;
    d.rows = p.item_count();
    d.list = area(left, top, width, height);
    s.rows_in_sight = d.rows;
    s.row_height = h + gap;
    for (size_t i = 0; i < d.rows; ++i) {
        Item item{};
        p.items->get(i, item);
        const int x = left + (i % 4) * (w + gap), y = top + (i / 4) * (h + gap);
        const bool custom = i < preview::Designs;
        const auto &sample = samplePalette(i);
        const bool focused = p.focus == i;
        if (!glass(parent, x, y, w, h, px(9), focused ? s.colors.highlight : s.colors.panel,
                   LV_OPA_90, focused)) {
            return -1;
        }
        const int inset = px(3);
        auto *img = custom ? preview::thumbnail(i, w - 2 * inset, h - 2 * inset) : nullptr;
        if (img && !placeImage(parent, img, x + inset, y + inset)) {
            return -1;
        }
        const int baseline = y + (img ? h - px(6) - lv_font_get_line_height(s.fonts.line)
                                      : (h - lv_font_get_line_height(s.fonts.line)) / 2);
        if (!img) {
            const int side = px(20);
            auto *chip = draw::box(parent, x + px(10), y + (h - side) / 2, side, side,
                                   sample.accent, LV_OPA_COVER, px(5));
            if (!chip) {
                return -1;
            }
            lv_obj_set_style_bg_grad_color(chip, lv_color_hex(sample.highlight), 0);
            lv_obj_set_style_bg_grad_dir(chip, LV_GRAD_DIR_VER, 0);
        }
        if (custom) {
            char digit[] = {static_cast<char>('0' + i), 0};
            auto *number = draw::label(parent, digit, s.fonts.line, img ? sample.accent : 0x080a10,
                                       x + px(10), baseline, px(20));
            if (!number) {
                return -1;
            }
            lv_obj_set_style_text_align(number, LV_TEXT_ALIGN_CENTER, 0);
        }
        const char *label = custom ? preview::name(static_cast<preview::Design>(i)) : item.text;
        const int indent = px(img ? 34 : 39);
        if (!draw::label(parent, label, s.fonts.line, img ? 0xffffff : s.colors.foreground,
                         x + indent, baseline, w - indent - px(4))) {
            return -1;
        }
        if (custom && static_cast<int>(i) == preview::design() &&
            !draw::box(parent, x + indent, y + h - px(5), px(25), px(2), s.colors.accent,
                       LV_OPA_COVER, px(1))) {
            return -1;
        }
        d.row[i].area = area(x, y, w, h);
        d.row[i].key = item_key(p, item, i);
        s.target(d.row[i].area, Hit::kSlot, i);
    }
    return 0;
}
} // namespace page
} // namespace ui
} // namespace nbt
