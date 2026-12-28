// SPDX-License-Identifier: MPL-2.0
#import "dashboard.hpp"

namespace preview {
namespace dash {
namespace {
constexpr RGB brass = 0xfbc379, amber = 0xffaa34, led = 0xd6ff97;
void ring(double x, double y, double r, bool main, double level) {
    disk(x, y, r + 3, 0x15120f);
    disk(x, y, r + 2, brass, .16, .5);
    disk(x, y, r, 0x060607);
    disk(x, y, r - 4, brass, .16, .6);
    for (int i = 0; i < 121; ++i) {
        double t = i / 120.;
        double a = t * 4.92 + 2.25;
        double l = r - (i % 10 == 0 ? 10 : 7);
        line({x + l * cos(a), y + l * sin(a)}, {x + (r - 5) * cos(a), y + (r - 5) * sin(a)}, brass,
             i % 10 == 0 ? 1 : .5, t <= level ? .95 : .23);
    }
    for (int i = 0; i < 230; ++i) {
        double t = i / 230., a = t * 6.2831853;
        double s = .5 + .5 * cos(a * 3 + 1);
        line({x + r * cos(a), y + r * sin(a)}, {x + r * cos(a + .028), y + r * sin(a + .028)},
             brass, .85, .07 + .75 * s * s);
    }
    double a = level * 4.92 + 2.25;
    double px = x + (r - 4) * cos(a), py = y + (r - 4) * sin(a);
    for (int i = 14; i > 1; --i) {
        disk(px, py, i, 0xff9a22, .036);
    }
    disk(px, py, 1.8, 0xffecb2);
    if (main) {
        disk(x, y, r - 13, brass, .14, .5);
        disk(x, y, r - 16, brass, .055, .5);
    }
}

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
    CGContextTranslateCTM(ctx, 159, 142);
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
void Deck::gold() {
    int running = 0;
    for (size_t i = 0; i < v.appTiles; ++i) {
        running += v.appActive[i];
    }
    ring(171, 116, 54, false, (first + active + 1.) / v.appTiles);
    ring(549, 116, 54, false, running / double(v.appTiles));
    ring(360, 118, 76, true, (active + 1.) / count);
    text(@"INDEX", 120, 96, 102, 9, brass, .24, true, true);
    text([NSString stringWithFormat:@"%02d", first + active + 1], 122, 123, 98, 31, white, -.34,
         true);
    text(@"ACTIVE", 498, 96, 102, 9, brass, .24, true, true);
    text([NSString stringWithFormat:@"%02d", running], 500, 123, 98, 31, white, -.34, true);
    icon(active, 360, 102, 39);
    text(label(active), 302, 142, 116, 15, white, .15, true);
    dock();
}
void Deck::retro() {
    RGB panel = 0x100f09;
    box(NSMakeRect(26, 45, 668, 151), 1, amber, .7, .9);
    double level = (first + active + 1.) / v.appTiles;
    for (int j = 0; j < 110; ++j) {
        double x = 37 + j * 5.9;
        double h = 6 + 14 * std::min(j / 58., 1.);
        RGB color = j >= 91 ? 0xff3d14 : amber;
        box(NSMakeRect(x, 73 - h, 4, h), 0, color, j < 110 * level ? .94 : .14);
    }
    line({26, 80}, {694, 80}, amber, .7, .75);
    for (double x : {288., 431.}) {
        line({x, 80}, {x, 196}, amber, .65, .82);
    }
    text(@"SYSTEM   /   01", 41, 94, 158, 10, amber, .3, false, true);
    coupe();
    for (int i = 0; i < 5; ++i) {
        box(NSMakeRect(43 + i * 48, 183, 39, 4), 0, amber, i == active ? 1 : .18);
    }
    box(NSMakeRect(298, 90, 123, 96), 3, 0x102e21);
    text(@"APP SELECT", 300, 102, 119, 10, led, .34, true, true);
    number(326, 117, (first + active + 1) / 10);
    number(366, 117, (first + active + 1) % 10);
    text(label(active).uppercaseString, 447, 108, 231, 20, amber, .4, false, true);
    text(@"CHANNEL MATRIX", 448, 135, 205, 10, amber, .3, false, true);
    box(NSMakeRect(447, 146, 230, 37), 1, panel);
    for (int i = 0; i < 29; ++i) {
        for (int j = 0; j < 4; ++j) {
            double t = .4 + .34 * sin(i * .36 + active) + .17 * sin(i * 1.41);
            box(NSMakeRect(449 + i * 8, 174 - j * 8, 5.5, 5.5), 0, j == 3 ? 0xff4018 : amber,
                t > j * .25 ? .96 : .18);
        }
    }
    dock();
    for (int y = 0; y < 270; y += 2) {
        line({0., double(y)}, {720., double(y)}, 0, .4, .18);
    }
}
} // namespace dash
} // namespace preview
