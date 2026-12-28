// SPDX-License-Identifier: MPL-2.0
#import "dashboard.hpp"

namespace preview {
namespace dash {
namespace {
constexpr RGB amber = 0xffaa34, led = 0xd6ff97;
void number(double x, double y, int digit) {
    const int bits[] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
    for (int i = 0; i < 7; ++i) {
        bool horizontal = i == 0 || i == 3 || i == 6;
        double dx = x + ((i == 1 || i == 2) ? 27 : 0);
        double dy = y + (i == 3 ? 62 : (i == 2 || i == 4 || i == 6) ? 31 : 0);
        bool on = (bits[digit] & (1 << i)) != 0;
        auto *slab = [NSBezierPath bezierPath];
        double len = horizontal ? 27 : 31;
        for (auto pt : {Point{1, 0}, Point{4, -3}, Point{len - 4, -3}, Point{len - 1, 0},
                        Point{len - 4, 3}, Point{4, 3}}) {
            Point p = {dx + (horizontal ? pt.x : pt.y), dy + (horizontal ? pt.y : pt.x)};
            if (slab.elementCount) {
                [slab lineToPoint:p];
            } else {
                [slab moveToPoint:p];
            }
        }
        [slab closePath];
        [ink(led, on ? 1 : .06) set];
        [slab fill];
    }
}
void coupe() {
    [NSGraphicsContext saveGraphicsState];
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextTranslateCTM(ctx, 183, 142);
    for (int side : {-1, 1}) {
        CGContextSaveGState(ctx);
        CGContextScaleCTM(ctx, 1, side);
        path({{-92, 0},
              {-91, 21},
              {-82, 29},
              {-62, 33},
              {-32, 32},
              {-29, 36},
              {-23, 36},
              {-24, 31},
              {33, 31},
              {60, 33},
              {84, 30},
              {91, 23},
              {93, 0}},
             amber, 1.4);
        path({{-26, 0}, {-22, 23}, {-2, 20}, {32, 20}, {52, 25}, {57, 0}}, amber, 1);
        path({{-23, 24}, {-3, 26}, {39, 26}, {50, 25}}, amber, .8);
        path({{0, 0}, {1, 19}, {32, 19}, {35, 0}}, amber, .8);
        path({{-77, 9}, {-36, 20}, {-24, 20}}, amber, .65);
        path({{-89, 12}, {-80, 14}, {-75, 26}, {-81, 25}, {-88, 17}}, amber, 1);
        line({-90, 4}, {-79, 5}, amber, 1.3);
        path({{82, 0}, {82, 26}, {87, 22}, {87, 7}}, amber, 1.2);
        for (double x : {-62., 59.}) {
            box(NSMakeRect(x - 12, 27, 24, 3), 1, amber, .75);
        }
        CGContextRestoreGState(ctx);
    }
    [NSGraphicsContext restoreGraphicsState];
}
} // namespace
void Deck::retro() {
    constexpr RGB red = 0xf8371a, paper = 0xffc957;
    Rect body = NSMakeRect(13, 13, 694, 244);
    box(body, 3, 0x0d0915);
    box(body, 3, amber, .75, .9);
    for (double x : {216., 503.}) {
        for (int i = 0; i < 42; i++) {
            int v1 = x < 300 ? 41 - i : i;
            double offset = x < 300 ? x - 4.45 * i : x + 4.45 * i;
            box(NSMakeRect(offset, 21, 3.8, 23), 0, red, v1 < (x < 300 ? 32 : 21) ? .76 : .16);
        }
    }
    text(@"M R H    /    8 4", 263, 24, 194, 12, paper, .4, true, true);
    text(@"RPM", 230, 36, 72, 12, amber, .3, true, true);
    text(@"KM/H", 419, 36, 74, 12, amber, .3, true, true);
    tools(655, 62, 32);
    line({13, 51}, {707, 51}, amber, .7, .8);
    line({13, 76}, {707, 76}, amber, .7, .8);
    for (double x : {76., 290., 429., 478.}) {
        line({x, 76}, {x, 213}, amber, .7, .8);
    }
    for (int i = 0; i < 9; ++i) {
        double x = 32 + i * 43.;
        text([NSString stringWithFormat:@"%d", i], x, 65, 21, 10, amber, .24, true, true);
        for (int j = 0; j < 4; ++j) {
            line({x + 15 + j * 10, 52}, {x + 15 + j * 10, 55}, amber, .8);
        }
    }
    text(@"120 KM/H", 478, 64, 126, 12, paper, .35, true, true);
    for (int i = 0; i < 3; i++) {
        text(@[ @"MODE", @"MAP", @"ABS" ][i], 21, 93 + i * 42, 48, 9, amber, .31, true, true);
        box(NSMakeRect(29, 102 + i * 42, 32, 18), 0, red, .19);
        text(@[ @"4", @"1", @"ON" ][i], 26, 111 + i * 42, 38, 12, red, .6, true, true);
    }
    text(@"ACTIVE AERO", 86, 91, 124, 10, amber, .3, false, true);
    text(@"REAR", 223, 91, 52, 10, red, .4, true, true);
    coupe();
    for (int i = 0; i < 4; i++) {
        line({100., 191 + i * 3.}, {267., 191 + i * 3.}, red, .5, .75);
    }
    text(@"CHANNEL", 297, 93, 126, 11, amber, .25, true, true);
    Rect lcd = NSMakeRect(307, 103, 106, 81);
    box(lcd, 5, 0x184733);
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:lcd xRadius:5 yRadius:5] addClip];
    gradient(lcd, 0x1b7d50, 0x032821, 25, .85, .85);
    [NSGraphicsContext restoreGraphicsState];
    box(lcd, 5, led, .28, .7);
    number(327, 112, ((first + active + 1) / 10) % 10);
    number(367, 112, (first + active + 1) % 10);
    text(@"SELECT", 306, 197, 108, 10, led, .28, true, true);
    text(@"kPa", 434, 94, 38, 10, amber, .3, true, true);
    for (int i = 0; i < 22; i++) {
        box(NSMakeRect(439, 197 - 4.3 * i, 29, 3.1), 0, red, i < 15 ? .83 : .19);
    }
    text(@"G-FORCE", 486, 92, 84, 10, paper, .31, false, true);
    for (int j = 0; j < 6; ++j) {
        for (int i = 0; i < 10; ++i) {
            disk(494 + i * 10, 108 + j * 9, 1.15, red, .37);
        }
    }
    disk(544, 132, 3.2, amber);
    for (int i = 0; i < 3; i++) {
        text(@[ @"OIL TEMP", @"FUEL", @"VOLT" ][i], 604, 101 + i * 23, 69, 9, paper, .26, false,
             true);
        text(@[ @"94", @"68", @"14.3" ][i], 661, 101 + i * 23, 38, 11, red, .46, true, true);
    }
    line({478, 165}, {707, 165}, amber, .6);
    text(label(active).uppercaseString, 487, 189, 208, 19, paper, .48, true, true);
    line({13, 213}, {707, 213}, amber, .8);
    double width = 694. / count;
    for (int i = 0; i < count; ++i) {
        double x = 13 + width * i;
        cells[i] = NSMakeRect(x, 213, width, 44);
        line({x, 213}, {x, 257}, amber, .7, .8);
        if (focused(i)) {
            box(NSInsetRect(cells[i], 3, 3), 0, focusColor(), .22);
            box(NSInsetRect(cells[i], 3, 3), 0, focusColor(), 1, .9);
        }
        text(label(i).uppercaseString, x + 6, 235, width - 12, 11, focused(i) ? led : paper, .42,
             true, true);
    }
    for (int y = 14; y < 256; y += 2) {
        line({14., double(y)}, {706., double(y)}, 0, .43, .22);
    }
}
} // namespace dash
} // namespace preview
