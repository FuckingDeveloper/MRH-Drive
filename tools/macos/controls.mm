// SPDX-License-Identifier: MPL-2.0
#import "dashboard.hpp"

namespace preview {
namespace dash {
void glyph(int type, double x, double y, double size, RGB color) {
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, x, y);
    CGContextScaleCTM(ctx, size / 20, size / 20);
    switch (type) {
    case 0:
        polygon({{0, -9}, {8, 8}, {0, 4}, {-8, 8}}, color);
        break;
    case 1:
        path({{-9, 1}, {-5, 1}, {-2, -7}, {2, 7}, {5, -1}, {9, -1}}, color, 2);
        break;
    case 2:
        for (int j = 0; j <= 18; ++j) {
            double a = 3.14 + j * .175;
            line({cos(a) * 6, sin(a) * 6 + 3}, {cos(a) * 8, sin(a) * 8 + 3}, color, 1.3);
        }
        line({0, 3}, {4, -2}, color, 1.7);
        disk(0, 3, 2, color);
        break;
    case 3:
        disk(-5, 5, 3.2, color);
        disk(5, 3, 3.2, color);
        path({{-2, 5}, {-2, -5}, {8, -7}, {8, 3}}, color, 1.8);
        line({-2, -3}, {8, -5}, color, 1.8);
        break;
    case 4:
        box(NSMakeRect(-8, -7, 16, 14), 3, color, 1, 1.4);
        path({{-5, -3}, {-2, 0}, {-5, 3}}, color, 1.5);
        line({1, 3}, {5, 3}, color, 1.4);
        break;
    case 5:
        for (int i = 0; i < 4; i++) {
            box(NSMakeRect(-7 + i % 2 * 8, -7 + i / 2 * 8, 6, 6), 1.4, color);
        }
        break;
    case 6:
        disk(0, 0, 5.6, color, 1, 2.4);
        for (int j = 0; j < 8; ++j) {
            double a = j * M_PI / 4;
            line({cos(a) * 5.5, sin(a) * 5.5}, {cos(a) * 7.4, sin(a) * 7.4}, color, 2.6);
        }
        break;
    case 7:
        polygon({{-8, -1},
                 {0, -8},
                 {8, -1},
                 {6, -1},
                 {6, 7},
                 {2, 7},
                 {2, 2},
                 {-2, 2},
                 {-2, 7},
                 {-6, 7},
                 {-6, -1}},
                color);
        break;
    case 8:
        path({{-7, 4}, {-7, 0}, {-5, -5}, {5, -5}, {7, 0}, {7, 4}, {-7, 4}}, color, 1.4);
        line({-7, 0}, {7, 0}, color, 1.5);
        for (double k : {-1., 1.}) {
            disk(4.5 * k, 2, 1, color);
            line({6 * k, 4}, {6 * k, 6}, color, 2.4);
        }
        break;
    case 9:
        box(NSMakeRect(-7, -3, 14, 10), 2, color);
        box(NSMakeRect(-3, -6, 6, 4), 1, color, 1, 1.4);
        break;
    }
    CGContextRestoreGState(ctx);
}
namespace {
void app(const Deck &deck, int i, double x, double y, double size, RGB color) {
    NSString *title = deck.label(i);
    NSArray *apps = @[ @"Android Auto", @"Diagnostics", @"Gauges", @"Music", @"Test" ];
    NSUInteger index = [apps indexOfObject:title];
    if (index != NSNotFound) {
        glyph(int(index), x, y, size, color);
    } else {
        deck.icon(i, x, y, size);
    }
}
void button(Deck &d, int i, double x, double y) {
    bool selected = d.v.focus == d.v.appTiles + 1 - i;
    d.buttons[i] = NSMakeRect(x - 14, y - 14, 28, 28);
    if (selected) {
        box(d.buttons[i], design() == Vector84 ? 1 : 9, d.c.accent);
    }
    RGB ink = selected ? black : design() == Vector84 ? d.c.accent : 0xe5e6ed;
    glyph(5 + i, x, y, 17, ink);
}
} // namespace
void Deck::tools(double x, double y, double gap) {
    button(*this, 0, x, y);
    button(*this, 1, x + gap, y);
}
void Deck::selectedTitle(Rect r, bool centered) {
    text(label(active), NSMinX(r), NSMidY(r), NSWidth(r), 12.5, white, .18, centered);
}
void Deck::sidebar(double y, double gap, bool color) {
    for (int i = 0; i < count; ++i) {
        double cy = y + i * gap;
        cells[i] = NSMakeRect(4, cy - gap / 2 + 1, 44, gap - 2);
        if (focused(i)) {
            box(NSMakeRect(9, cy - 16, 33, 32), 9, white, .11);
            box(NSMakeRect(0, cy - 9, 2, 18), 1, focusColor());
        }
        if (color) {
            icon(i, 25.5, cy, 22);
        } else {
            app(*this, i, 25.5, cy, 18, focused(i) ? white : 0x9ea0ab);
        }
        if (v.appActive[first + i]) {
            disk(41, cy - 9, 1.5, 0x6ddfb6);
        }
    }
    button(*this, 0, 25.5, 218);
    button(*this, 1, 25.5, 252);
}
void Deck::shortcuts(double x, double y, double step) {
    for (int i = 0; i < count; ++i) {
        double cx = x + i * step;
        cells[i] = NSMakeRect(cx - step * .48, y - 15, step * .96, 30);
        bool on = focused(i);
        if (on) {
            for (int j = 15; j > 4; --j) {
                disk(cx, y, j, focusColor(), .022);
            }
            box(NSMakeRect(cx - 10, y + 13, 20, 1.6), .8, focusColor());
        }
        app(*this, i, cx, y, 18, on ? white : 0xb6b8bf);
        if (v.appActive[first + i]) {
            disk(cx + 10, y - 7, 1.55, 0x80e9c9);
        }
    }
}
void Deck::indicator() {
    if (v.appPicked) {
        shade(NSMakeRect(225, 6, 270, 24), 12, 0x151210, .98);
        text(str(v.lines[0]), 236, 18, 248, 12, focusColor(), .2, true);
    }
    if (v.appTiles > 5) {
        int pages = int((v.appTiles + 4) / 5);
        for (int k = 0; k < pages; ++k) {
            disk(360 + (k - (pages - 1) * .5) * 9, 265, k == first / 5 ? 2.3 : 1.55, white,
                 k == first / 5 ? 1 : .45);
        }
    }
}
} // namespace dash
} // namespace preview
