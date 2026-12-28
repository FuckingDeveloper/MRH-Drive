// SPDX-License-Identifier: MPL-2.0
#include "menus.hpp"
#include "nbt/ui/draw.hpp"
#include "themes.hpp"
namespace nbt {
namespace ui {
const Palette &originalPalette(Theme theme);
namespace page {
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
        const auto &sample = custom ? preview::colors(static_cast<preview::Design>(i))
                                    : originalPalette(i == 10   ? kThemeMini
                                                      : i == 11 ? kThemeSupra
                                                                : kThemeBmw);
        const bool focused = p.focus == i;
        if (!glass(parent, x, y, w, h, px(9), focused ? s.colors.highlight : s.colors.panel,
                   LV_OPA_90, focused)) {
            return -1;
        }
        const int side = px(24);
        auto *chip = draw::box(parent, x + px(9), y + (h - side) / 2, side, side, sample.accent,
                               LV_OPA_COVER, px(6));
        if (!chip) {
            return -1;
        }
        lv_obj_set_style_bg_grad_color(chip, lv_color_hex(sample.highlight), 0);
        lv_obj_set_style_bg_grad_dir(chip, LV_GRAD_DIR_VER, 0);
        if (custom) {
            char digit[] = {static_cast<char>('0' + i), 0};
            auto *number = draw::label(parent, digit, s.fonts.line, 0x080a10, x + px(9),
                                       y + (h - lv_font_get_line_height(s.fonts.line)) / 2, side);
            if (!number) {
                return -1;
            }
            lv_obj_set_style_text_align(number, LV_TEXT_ALIGN_CENTER, 0);
        }
        const char *label = custom ? preview::name(static_cast<preview::Design>(i)) : item.text;
        if (!draw::label(parent, label, s.fonts.line, s.colors.foreground, x + px(39),
                         y + (h - lv_font_get_line_height(s.fonts.line)) / 2, w - px(44))) {
            return -1;
        }
        if (custom && static_cast<int>(i) == preview::design() &&
            !draw::box(parent, x + px(39), y + h - px(8), px(25), px(2), s.colors.accent,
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
