// SPDX-License-Identifier: MPL-2.0
#import "dashboard.hpp"

namespace preview {
namespace dash {
namespace {
void dial(double x, double y, double size, bool primary) {
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, x, y);
    CGContextRotateCTM(ctx, .31);
    CGContextScaleCTM(ctx, size * .64, size);
    // Specular highlights follow the tilted metal bezel, not the glass face.
    for (int i = 14; i > 0; --i) {
        disk(0, 0, 80 + i, 0x000000, .12);
    }
    disk(0, 0, 80, 0x090807);
    for (int j = 0; j < 320; ++j) {
        double a = j * 2 * M_PI / 320;
        double shine = pow(.5 + .5 * cos(3 * a + .8), 4);
        double flare = pow(.5 + .5 * cos(2 * a - 1.6), 7);
        auto p = [&](double r, double t) { return Point{r * cos(t), r * sin(t)}; };
        line(p(78, a), p(78, a + .02), 0xcba37e, 5, .03 + .18 * shine);
        line(p(80, a), p(80, a + .022), 0xe5d6be, .67, .06 + .5 * shine);
        line(p(74, a), p(74, a + .023), 0xf39630, primary ? 1.1 : .7, .12 + .68 * flare);
        if (primary && (a < 1.8 || a > 4.9)) {
            line(p(74, a), p(74, a + .021), 0xff8e17, 7, .055);
            line(p(74, a), p(74, a + .021), 0xffbb60, .9, .95);
        }
        if (primary && j % 2 == 0) {
            line(p(70, a), p(j % 10 == 0 ? 66 : 68, a), 0xd6ac7d, .45, .26);
        }
    }
    disk(0, 0, 64, 0x020202);
    CGContextRestoreGState(ctx);
}
void climate(double x) {
    text(@"–", x, 248, 14, 18, 0xcacdd2, 0, true);
    text(@"22.0°", x + 19, 244, 51, 17, white, -.14, true);
    text(@"AUTO", x + 21, 258, 41, 7, 0xb0b4bb, .24, true);
    text(@"+", x + 74, 248, 14, 18, 0xcacdd2, 0, true);
    gradient(NSMakeRect(x, 264, 88, 1.4), 0x2d99ff, 0xf73127, 0);
}
} // namespace
void Deck::gold() {
    text(@"120", 16, 33, 93, 38, white, -.23);
    text(@"km/h", 34, 60, 55, 11, 0xd5d1c9, -.08);
    box(NSMakeRect(26, 177, 30, 35), 2, 0xf1eee9);
    text(@"LIMIT", 26, 185, 30, 7, black, .41, true);
    text(@"120", 26, 199, 30, 14, black, .39, true);
    text(@"592 km", 19, 247, 70, 12, white, .08);
    disk(98, 240, 16, white, .055);
    disk(98, 240, 16, white, .21, .6);
    text(@"21°", 82, 240, 32, 12, white, .04, true);
    glyph(3, 202, 20, 12, 0xe3d1ba);
    text(@"MEDIA", 213, 20, 72, 11, 0xf1e8df, .1);
    gradient(NSMakeRect(99, 34, 120, 1), 0x050302, 0x99764d, 0);
    gradient(NSMakeRect(219, 34, 120, 1), 0x99764d, 0x050302, 0);
    selectedTitle(NSMakeRect(115, 40, 208, 19));
    text(v.appActive[first + active] ? @"Running" : @"My applications", 129, 66, 180, 9.5, 0xb6aea7,
         0, true);
    // Each exposed sleeve is a real slot; the selection rotates to the front.
    const Art art[] = {Peak, Clouds, Coupe, Planet, Road};
    for (int distance = 2; distance >= 0; --distance) {
        for (int i = 0; i < count; ++i) {
            int offset = (i - active + count) % count;
            if (offset > count / 2) {
                offset -= count;
            }
            if (abs(offset) != distance) {
                continue;
            }
            double size = distance == 0 ? 108 : distance == 1 ? 88 : 69;
            double cx = 219 + (offset < 0 ? -1 : 1) * (distance == 2 ? 81 : distance == 1 ? 54 : 0);
            auto face = NSMakeRect(cx - size / 2, 135 - size / 2, size, size);
            shade(face, 1, black, 1, 8);
            picture(art[(first + i) % 5], face, 1, .5,
                    distance == 0   ? 1
                    : distance == 1 ? .59
                                    : .32);
            box(face, 1, white, .16, .5);
            if (!distance) {
                text(@"A  U  R  U  M", cx - 47, 92, 94, 7.5, white, .24, true);
                if (focused(i)) {
                    box(NSMakeRect(cx - 17, 194, 34, 1), .5, focusColor());
                }
                cells[i] = face;
            } else {
                double edge = distance == 1 ? 54 : 98;
                cells[i] = NSMakeRect(219 + (offset < 0 ? -(size / 2 + fabs(cx - 219)) : edge),
                                      NSMinY(face), size / 2 + fabs(cx - 219) - edge, size);
            }
        }
    }
    glyph(0, 126, 207, 14, white);
    text(@"280 m", 138, 208, 45, 11);
    transport(221, 226, 32);
    text(@"Comfort", 276, 208, 67, 10, 0xcabda6, .1, true);
    dial(635, 128, .86, false);
    dial(532, 128, .94, false);
    dial(414, 128, 1.09, true);
    text(@"D", 372, 115, 84, 38, white, -.32, true);
    text(@"COMFORT", 375, 145, 78, 10, 0xe5e2dc, .18, true);
    text(@"Trip", 491, 106, 82, 12, white, .15, true);
    text(@"578.2 km", 491, 129, 82, 12, white, 0, true);
    text(@"1:25 h", 491, 146, 82, 10, 0xbcb8b3, 0, true);
    text(@"Moscow", 599, 106, 72, 11, white, .16, true);
    text(@"Cloudy", 600, 128, 70, 11, white, 0, true);
    text(@"12°", 599, 145, 72, 12, white, 0, true);
    text(@"132 025 km", 401, 246, 93, 11, white, 0, true);
    for (int i = 0; i < 18; i++) {
        box(NSMakeRect(509 + i * 4, 242, 2.4, 8), .3, white, i < 13 ? .9 : .2);
    }
    text(@"68%", 589, 246, 49, 11);
    tools(655, 244, 37);
}
void Deck::orbit() {
    icon(active, 26, 19, 18);
    selectedTitle(NSMakeRect(43, 10, 145, 18), false);
    text(@"D", 286, 28, 30, 16, white, .27, true);
    for (double d : {-1., 1.}) {
        double x = 301 + 56 * d;
        line({x - 4 * d, 28}, {x + 3 * d, 28}, d > 0 ? 0x66e48a : 0x5d5c6e, 3.8);
        polygon({{x + d * 2, 22}, {x + d * 9, 28}, {x + d * 2, 34}}, d > 0 ? 0x66e48a : 0x5d5c6e);
    }
    text(@"120", 34, 125, 155, 65, white, .26);
    text(@"km/h", 40, 166, 88, 13, 0xc9c5cd);
    auto route = NSMakeRect(362, 51, 97, 46);
    box(route, 7, 0x10121d, .68);
    box(route, 7, white, .18, .6);
    turn(380, 74, 16);
    text(@"860 m", 397, 66, 59, 13, white, .28);
    text(@"Turn right", 397, 82, 60, 9, 0xcac6ce);
    auto media = NSMakeRect(515, 58, 139, 145);
    box(media, 10, 0x12131e, .66);
    box(media, 10, white, .13, .65);
    disk(584, 78, 44, 0xff8678, .14, 2);
    picture(Planet, NSMakeRect(543, 37, 82, 82), 41);
    text(@"Afterglow", 521, 137, 127, 13, white, .24, true);
    text(@"Night Drive", 521, 154, 127, 10, 0xbab5bf, 0, true);
    transport(584, 181, 31, 0xdedce0);
    box(NSMakeRect(668, 71, 103, 119), 9, white, .045);
    text(@"12°", 682, 128, 44, 18, white, .12);
    text(@"Cloudy", 680, 149, 58, 10, 0xbab5bf);
    text(@"Trip A    642 km", 37, 242, 121, 11, 0xd8d6df);
    box(NSMakeRect(160, 241, 91, 2), 1, white, .2);
    gradient(NSMakeRect(160, 241, 62, 2), 0x9d2622, 0xff6558, 0);
    text(@"68%", 260, 242, 38, 10, white, .2);
    shortcuts(329, 241, 36);
    text(@"ODO    12 738 km", 536, 242, 138, 11, 0xd8d6df);
    tools(657, 19, 36);
}
void Deck::horizon() {
    text(@"MY MODES", 48, 19, 167, 11, 0xff675e, .19);
    text(@"SPORT", 47, 54, 258, 26, white, -.18);
    text(@"A dynamic driving experience", 48, 84, 202, 12, white, .06);
    text(@"for pure driving pleasure.", 48, 99, 212, 12, white, .06);
    path({{23, 126}, {18, 131}, {23, 136}}, 0xf4745e, 1.4);
    glyph(0, 566, 19, 13, white);
    text(@"TRACE", 585, 19, 45, 10, white, .35);
    text(str(clockText()), 644, 19, 62, 13, white, .19, true);
    Rect panel = horizonPanel();
    box(panel, 2, 0x131c33, .79);
    box(panel, 2, white, .1, .5);
    icon(active, 71, 185, 23);
    line({94, 172}, {94, 198}, white, .25, .28);
    selectedTitle(NSMakeRect(106, 174, 124, 22), false);
    // A compact icon band like the My Modes footer, with separate climate ends.
    gradient(NSMakeRect(0, 210, 720, 60), 0x040608, 0x000000, 90, 0, 1);
    box(NSMakeRect(0, 226, 720, 44), 0, 0x06080c, .9);
    climate(28);
    climate(604);
    shortcuts(348 - 19 * (count - 1), 246, 38);
    tools(462, 246, 36);
}
} // namespace dash
} // namespace preview
