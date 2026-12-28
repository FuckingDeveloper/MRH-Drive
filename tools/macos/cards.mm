// SPDX-License-Identifier: MPL-2.0
#import "dashboard.hpp"

namespace preview {
namespace dash {
namespace {
// An illustrated city grid, never a live navigation instruction.
void map(Rect r, RGB route) {
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:r xRadius:12 yRadius:12] addClip];
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextTranslateCTM(ctx, NSMidX(r), NSMidY(r));
    bool mint = design() == Mint;
    box(NSMakeRect(-240, -135, 480, 270), 0, mint ? 0x1e2221 : 0x242630);
    [NSGraphicsContext saveGraphicsState];
    CGContextRotateCTM(ctx, -.36);
    for (int j = -7; j <= 7; ++j) {
        for (int i = -9; i <= 9; ++i) {
            double x = i * 31. + (j % 3) * 8., y = j * 18.;
            box(NSMakeRect(x, y, 29, 16), 2,
                (i * i + j * j) % 13 == 0 ? 0x293d35
                : mint                    ? 0x292c2b
                                          : 0x30333e);
        }
    }
    [NSGraphicsContext restoreGraphicsState];
    auto *river = [NSBezierPath bezierPath];
    [river moveToPoint:{-25, -145}];
    [river curveToPoint:{94, 154} controlPoint1:{210, -104} controlPoint2:{-67, 53}];
    [ink(0x0e151b) set];
    river.lineWidth = 28;
    [river stroke];
    path({{-220, 72}, {-80, 38}, {34, 40}, {210, -22}}, 0x55575c, 4);
    path({{-95, -130}, {-60, -14}, {-76, 42}, {-13, 130}}, 0x515254, 3);
    path({{100, -112}, {72, -54}, {118, 52}, {168, 127}}, 0x4b4c52, 3);
    disk(-76, 39, 9, 0x78797e, .85, 3);
    path({{-222, -65},
          {-147, -59},
          {-124, -41},
          {-55, -36},
          {-14, -12},
          {8, 10},
          {26, 41},
          {36, 141}},
         black, 5);
    path({{-222, -65},
          {-147, -59},
          {-124, -41},
          {-55, -36},
          {-14, -12},
          {8, 10},
          {26, 41},
          {36, 141}},
         route, 2.4);
    disk(8, 10, 26, route, .09);
    disk(8, 10, 14, route);
    path({{3, 15}, {10, 3}, {13, 16}, {8, 12}, {3, 15}}, black, 1.9);
    [NSGraphicsContext restoreGraphicsState];
}

void graph(Rect r, RGB color) {
    for (int j = 0; j < 5; ++j) {
        double y = r.origin.y + j * r.size.height / 4;
        line({NSMinX(r), y}, {NSMaxX(r), y}, white, .5, .13);
    }
    for (int k = 0; k < 3; ++k) {
        auto *p = [NSBezierPath bezierPath];
        for (int i = 0; i < 130; ++i) {
            double t = i / 129.;
            double value = .5 + (.1 + .2 * t) * sin(t * 12 + k * .74) + .08 * cos(28 * t + k) +
                           .07 * sin(55 * t);
            Point pt = {r.origin.x + r.size.width * t, r.origin.y + r.size.height * value};
            if (i) {
                [p lineToPoint:pt];
            } else {
                [p moveToPoint:pt];
            }
        }
        p.lineWidth = 1.6;
        [ink(color, 1 - .34 * k) set];
        [p stroke];
    }
}
void meter(double x, double y) {
    for (int i = 0; i < 34; i++) {
        double a = 3.45 + i * .076;
        line({x + 32 * cos(a), y + 32 * sin(a)}, {x + 39 * cos(a), y + 39 * sin(a)},
             i < 23 ? 0xffbe76 : white, 2, i < 23 ? 1 : .18);
    }
    line({x, y}, {x + 17, y - 18}, white, 2);
    disk(x, y, 3, white);
}
void equalizer(double x, double y, RGB color) {
    for (int i = 0; i < 12; ++i) {
        double h = 4 + fabs(18 * sin(i * .74) * cos(i * .31));
        box(NSMakeRect(x + i * 5, y - h, 3, 2 * h), 1.5, color, .88);
    }
}
} // namespace
// A small rear silhouette anchored to the near bend of the illuminated road.
void roadster() {
    [NSGraphicsContext saveGraphicsState];
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextTranslateCTM(ctx, 386, 187);
    CGContextScaleCTM(ctx, .89, .89);
    auto ellipse = [](Rect r, RGB color, double alpha) {
        [ink(color, alpha) set];
        [[NSBezierPath bezierPathWithOvalInRect:r] fill];
    };
    ellipse(NSMakeRect(-53, -3, 106, 13), 0x080312, .64);
    for (double k = 1; k < 7; ++k) {
        ellipse(NSMakeRect(-33 - k, k - 3, 66 + 2 * k, k * 2), 0xff3e2e, .055);
    }
    box(NSMakeRect(-37, -17, 11, 21), 3, black);
    box(NSMakeRect(26, -17, 11, 21), 3, black);
    auto *shell = [NSBezierPath bezierPath];
    [shell moveToPoint:{-36, 0}];
    [shell curveToPoint:{-35, -23} controlPoint1:{-40, -10} controlPoint2:{-40, -20}];
    [shell curveToPoint:{-22, -34} controlPoint1:{-30, -26} controlPoint2:{-26, -33}];
    [shell curveToPoint:{22, -34} controlPoint1:{-17, -37} controlPoint2:{17, -37}];
    [shell curveToPoint:{35, -23} controlPoint1:{26, -33} controlPoint2:{30, -26}];
    [shell curveToPoint:{36, 0} controlPoint1:{40, -20} controlPoint2:{40, -10}];
    [shell closePath];
    [[[NSGradient alloc] initWithStartingColor:ink(0x958085)
                                   endingColor:ink(0x100f19)] drawInBezierPath:shell angle:90];
    [ink(0xffbeb1, .8) set];
    shell.lineWidth = .6;
    [shell stroke];
    auto *glass = [NSBezierPath bezierPath];
    [glass moveToPoint:{-27, -23}];
    [glass lineToPoint:{-20, -32}];
    [glass curveToPoint:{20, -32} controlPoint1:{-10, -34} controlPoint2:{10, -34}];
    [glass lineToPoint:{27, -23}];
    [glass closePath];
    [ink(0x151524) set];
    [glass fill];
    path({{-34, -20}, {-22, -18}, {22, -18}, {34, -20}}, 0x1b1118, 4);
    path({{-34, -20}, {-22, -18}, {22, -18}, {34, -20}}, 0xff3730, 1.3);
    box(NSMakeRect(-31, -5, 62, 7), 3, black);
    box(NSMakeRect(-8, -13, 16, 6), 1, 0x211c23);
    for (int k : {-1, 1}) {
        double dir = k;
        line({dir * 32, -24}, {dir * 41, -25}, 0x211e2c, 3);
        line({dir * 34, -20}, {dir * 23, -18}, 0xff3820, 6, .22);
        line({dir * 34, -20}, {dir * 23, -18}, 0xffb3a5, 1.6);
        line({dir * 28, -3}, {dir * 22, -3}, 0x90808a, 1.4);
    }
    [NSGraphicsContext restoreGraphicsState];
}

void Deck::cards() {
    Rect frames[] = {NSMakeRect(21, 46, 242, 209), NSMakeRect(273, 46, 205, 209),
                     NSMakeRect(488, 46, 210, 96), NSMakeRect(488, 152, 100, 103),
                     NSMakeRect(598, 152, 100, 103)};
    if (count == 2) {
        frames[0].size.width = 333;
        frames[1] = NSMakeRect(365, 46, 333, 209);
    } else if (count == 3) {
        frames[2].size.height = 209;
    } else if (count == 4) {
        frames[3].size.width = 210;
    }
    for (int i = 0; i < count; ++i) {
        Rect r = frames[i];
        double x = NSMinX(r), y = NSMinY(r), w = NSWidth(r);
        box(r, 11, 0x333640, .94);
        NSString *title = label(i);
        if (i < 2) {
            if ([title isEqual:@"Android Auto"]) {
                map(r, 0xc3d4ff);
                box(NSMakeRect(x + 12, y + 12, w - 24, 40), 8, 0x161821, .95);
                icon(i, x + 34, y + 32, 23);
                text(title, x + 54, y + 32, w - 76, 15, white, .24);
            } else {
                graph(NSMakeRect(x + 14, y + 64, w - 28, 84), 0xf5c1a8);
                icon(i, x + 31, y + 30, 29);
                text(title, x + 54, y + 30, w - 74, 15, white, .24);
                for (int j = 0; j < 24; ++j) {
                    box(NSMakeRect(x + 16 + j * (w - 32) / 24, y + 180, 3, 7), 1, c.accent,
                        j < 17 ? .85 : .22);
                }
            }
        } else if (i == 2) {
            if (count == 3) {
                meter(x + 105, y + 131);
                box(NSMakeRect(x + 32, y + 180, 146, 3), 1, c.accent, .3);
            } else {
                meter(x + 156, y + 65);
            }
            icon(i, x + 30, y + 29, 25);
            text(title, x + 18, y + 66, 100, 15, white, .24);
        } else {
            if ([title isEqual:@"Music"]) {
                equalizer(x + w / 2 - 28, y + 38, 0xf6abc3);
            } else {
                icon(i, x + w / 2, y + 37, 32);
            }
            text(title, x + 7, y + 78, w - 14, 13, white, .25, true);
        }
        tile(i, r, 11);
    }
    if (count == 1) {
        graph(NSMakeRect(301, 86, 360, 114), c.accent);
    }
}
void Deck::minimal() {
    double h = 206. / count;
    for (int i = 0; i < count; ++i) {
        double y = 47 + h * i;
        Rect r = NSMakeRect(22, y, 258, h - 5);
        bool on = focused(i);
        box(r, 10, on ? c.accent : 0x161818);
        icon(i, 44, NSMidY(r), 22);
        text(label(i), 67, NSMidY(r), 178, 14, on ? 0x0b2826 : white, on ? .33 : .12);
        double m = NSMidY(r);
        path({{257, m - 4}, {261, m}, {257, m + 4}}, on ? 0x17453e : white, 1.5, .75);
        tile(i, r, 10);
    }
    Rect r = NSMakeRect(293, 47, 406, 201);
    map(r, 0xf3ee87);
    box(NSMakeRect(307, 60, 159, 36), 10, 0x090c0c, .94);
    icon(active, 326, 78, 20);
    text(label(active), 345, 78, 111, 12, white, .24);
    text(@"DEMO", 637, 229, 48, 9, 0xb7bbb9, .2, true, true);
}
void Deck::weather() {
    text(str(clockText()), 44, 108, 308, 65, white, -.25, true);
    text(label(active), 46, 158, 304, 17, white, .15, true);
    Rect r = NSMakeRect(388, 57, 286, 124);
    box(r, 15, 0x0b0e16, .68);
    box(r, 15, white, .11, .5);
    text(@"Weather", 407, 80, 138, 13, white, .2);
    text(@"DEMO", 606, 80, 49, 9, c.muted, .18, true, true);
    text(@"12°", 406, 118, 100, 34, white, -.12);
    text(@"Thunderstorm", 408, 151, 140, 12, c.muted, .08);
    auto *bolt = [NSBezierPath bezierPath];
    [bolt moveToPoint:{600, 128}];
    [bolt lineToPoint:{616, 128}];
    [bolt lineToPoint:{604, 145}];
    [bolt lineToPoint:{612, 145}];
    [bolt lineToPoint:{591, 166}];
    [bolt lineToPoint:{597, 149}];
    [bolt lineToPoint:{591, 149}];
    [bolt closePath];
    [ink(0xffaa34) set];
    [bolt fill];
    disk(618, 119, 15, 0xc6d4e5);
    disk(600, 111, 21, 0xf8fcff);
    disk(579, 119, 15, 0xf8fcff);
    box(NSMakeRect(578, 116, 38, 18), 6, 0xf8fcff);
    dock();
}
} // namespace dash
} // namespace preview
