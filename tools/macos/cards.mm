// SPDX-License-Identifier: MPL-2.0
#import "dashboard.hpp"

namespace preview {
namespace dash {
namespace {
constexpr RGB pale = 0xb6ebe2, lemon = 0xffef8c;
void playback() {
    Rect panel = NSMakeRect(286, 33, 195, 222);
    shade(panel, 10, 0x242630);
    auto cover = NSMakeRect(298, 45, 171, 123);
    picture(Clouds, cover, 6);
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:cover xRadius:6 yRadius:6] addClip];
    gradient(NSMakeRect(298, 114, 171, 56), 0x241d35, 0x291e34, 90, 0, .92);
    [NSGraphicsContext restoreGraphicsState];
    text(@"Love in peace", 306, 143, 145, 12, white, .21);
    text(@"Ocean", 306, 157, 145, 9, 0xcac6d0);
    box(NSMakeRect(300, 183, 167, 2), 1, 0x10111a);
    box(NSMakeRect(300, 183, 49, 2), 1, 0xa9a5ae);
    disk(349, 184, 3.4, white);
    text(@"01:14", 300, 195, 43, 8, 0xb6b8bf);
    text(@"04:12", 443, 195, 33, 8, 0xb6b8bf);
    shade(NSMakeRect(368, 209, 32, 32), 16, 0x333540, 1, 7);
    transport(384, 225, 47);
}
void atlas() {
    Rect r = NSMakeRect(61, 33, 213, 222);
    shade(r, 10, 0x171a20);
    picture(City, r, 10, .18, .76);
    box(r, 10, 0x202438, .37);
    path({{78, 237}, {102, 189}, {127, 169}, {153, 170}, {158, 138}, {174, 110}, {177, 73}},
         0x858697, 3);
    shade(NSMakeRect(74, 46, 187, 45), 7, 0x252731, .98, 8);
    turn(97, 68, 20);
    text(@"500 m", 130, 61, 103, 15, white, .22, true);
    text(@"Tverskaya St", 127, 78, 109, 10, 0xc5c5ce, .05, true);
    disk(155, 164, 18, 0x191b25, .66);
    disk(155, 164, 16, white, .43, .85);
    glyph(0, 155, 164, 19, white);
    shade(NSMakeRect(75, 211, 30, 30), 15, 0x262933, .95, 6);
    for (int k = -1; k <= 1; ++k) {
        disk(90 + k * 5, 226, 1.4, white);
    }
}
void forecast() {
    auto r = NSMakeRect(493, 150, 212, 105);
    shade(r, 10, 0x252833);
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:r xRadius:10 yRadius:10] addClip];
    disk(683, 156, 49, 0xe8912e, .16);
    disk(683, 156, 34, 0xffac37);
    [NSGraphicsContext restoreGraphicsState];
    text(@"24°", 505, 180, 61, 28, white, .13);
    text(@"Sunny", 562, 185, 69, 11, white, .15);
    text(@"Air quality", 506, 218, 87, 10, 0xbebfc8);
    text(@"UV index", 506, 236, 87, 10, 0xbebfc8);
    text(@"Good", 653, 218, 49, 10);
    text(@"Low", 653, 236, 49, 10);
}
void ticket() {
    text(@"My flights", 85, 29, 127, 15, pale, .04);
    path({{74, 24}, {69, 29}, {74, 34}}, pale, 1.3);
    text(@"LY8066", 262, 29, 77, 14, pale, .06);
    auto pass = NSMakeRect(66, 53, 266, 108);
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:pass xRadius:15 yRadius:15] addClip];
    gradient(pass, 0xc4f0e9, 0x9bd5ca, 5);
    for (int i = 0; i < 30; ++i) {
        double y = 37 + i * 5;
        auto *p = [NSBezierPath bezierPath];
        [p moveToPoint:{55, y}];
        [p curveToPoint:{347, y + 4}
            controlPoint1:{189, y - 48 + i * 3}
            controlPoint2:{192, y + 26 - i * 2.}];
        p.lineWidth = .42;
        [ink(0x398675, .2) set];
        [p stroke];
    }
    gradient(NSMakeRect(174, 53, 25, 108), 0x438377, 0x31665f, 0, 0, .23);
    gradient(NSMakeRect(199, 53, 23, 108), 0xffffff, 0x97e2ce, 0, .17, 0);
    [NSGraphicsContext restoreGraphicsState];
    disk(199, 45, 14, 0);
    disk(199, 169, 14, 0);
    RGB dark = 0x122825, muted = 0x46635d;
    text(@"LHR", 84, 80, 89, 21, dark, .55);
    text(@"JFK", 274, 80, 54, 21, dark, .55);
    text(@"London", 84, 98, 90, 11, muted);
    text(@"New York", 259, 98, 72, 11, muted);
    text(@"10:15 AM", 84, 124, 98, 14, dark, .34);
    text(@"1:05 PM", 257, 124, 74, 14, dark, .34);
    text(@"Fri, 25 Sep", 84, 141, 96, 10, muted);
    text(@"Fri, 25 Sep", 260, 141, 72, 10, muted);
    box(NSMakeRect(66, 174, 266, 96), 13, 0x171818);
    for (int i = 0; i < 2; ++i) {
        double y = 197 + i * 36;
        disk(89, y, 9, 0x337954, 1, 2.1);
        disk(89, y, 3, 0x73daa0);
        text(i ? @"Check-in counter opened" : @"Online check-in", 108, y, 163, 11.3, white, .08);
        text(i ? @"2:35 h" : @"2:45 h", 277, y, 52, 11, 0x70d49a, .18);
    }
    gradient(NSMakeRect(66, 218, 266, 52), 0x000000, 0x000000, 90, 0, 1);
}
void routeMap() {
    Rect panel = NSMakeRect(347, 9, 364, 252);
    picture(City, panel, 19, .74, .72);
    // The path follows the river crossing on the atlas, in its cropped coordinates.
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:panel xRadius:19 yRadius:19] addClip];
    auto *p = [NSBezierPath bezierPath];
    [p moveToPoint:{340, 153}];
    [p curveToPoint:{426, 165} controlPoint1:{372, 163} controlPoint2:{403, 162}];
    [p curveToPoint:{535, 140} controlPoint1:{482, 166} controlPoint2:{508, 139}];
    [p curveToPoint:{575, 156} controlPoint1:{550, 140} controlPoint2:{565, 147}];
    [ink(0) set];
    p.lineWidth = 4;
    [p stroke];
    [ink(lemon) set];
    p.lineWidth = 2;
    [p stroke];
    [NSGraphicsContext restoreGraphicsState];
    disk(575, 156, 10.5, lemon);
    polygon({{568, 151}, {581, 155}, {578, 157}, {577, 163}}, 0x151710);
    box(NSMakeRect(357, 19, 131, 55), 11, 0x101010, .94);
    line({378, 55}, {378, 34}, white, 2.8);
    polygon({{372, 39}, {378, 30}, {384, 39}}, white);
    text(@"80 m", 399, 36, 81, 18, white, .28);
    text(@"A4   West", 400, 56, 81, 11, white, .14);
    box(NSMakeRect(357, 169, 149, 82), 12, 0x101010, .95);
    disk(375, 187, 4, lemon);
    line({375, 191}, {375, 202}, lemon, 1);
    text(@"2:59 PM", 387, 188, 68, 10, white, .15);
    box(NSMakeRect(446, 177, 49, 20), 10, white, .09);
    text(@"34 min", 446, 187, 49, 10, white, .19, true);
    text(@"Drive to", 371, 214, 119, 15, white, .21);
    text(@"the airport", 371, 232, 125, 15, white, .21);
}
} // namespace
void Deck::cards() {
    sidebar(27, 39, false);
    selectedTitle(NSMakeRect(64, 7, 210, 17), false);
    text(@"5G      24°", 574, 16, 77, 10.5, white, .12);
    text(str(clockText()), 655, 16, 50, 11, white, .22, true);
    atlas();
    playback();
    forecast();
    auto r = NSMakeRect(493, 33, 212, 105);
    shade(r, 10, 0x20212a);
    picture(Coupe, r, 10, .5, .98);
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:r xRadius:10 yRadius:10] addClip];
    gradient(r, 0x1b1d27, 0x171820, 0, 1, 0);
    [NSGraphicsContext restoreGraphicsState];
    text(@"420i", 505, 54, 94, 18, white, .26);
    text(@"F32", 506, 72, 65, 10, 0xcdcdd2);
    text(@"324 km", 506, 120, 71, 11);
}
void Deck::minimal() {
    sidebar(25, 39, true);
    line({51, 13}, {51, 257}, white, .5, .24);
    ticket();
    routeMap();
    if (active || first) {
        selectedTitle(NSMakeRect(510, 20, 190, 20));
    }
}
void Deck::weather() {
    box(NSMakeRect(0, 0, 51, 270), 0, 0x030304, .95);
    sidebar(26, 39, false);
    text(str(clockText()), 75, 104, 311, 60, white, -.24, true);
    text(str(calendarText()), 75, 151, 311, 14, white, .13, true);
    for (int i = 0; i < 2; ++i) {
        double x = 124 + i * 105.;
        box(NSMakeRect(x, 187, 98, 30), 15, 0x070810, .54);
        glyph(i ? 9 : 7, x + 21, 202, 15, white);
        text(i ? @"Work" : @"Home", x + 37, 202, 59, 12, white, .2);
    }
    auto r = NSMakeRect(415, 55, 248, 161);
    box(r, 14, 0x090b10, .64);
    box(r, 14, white, .08, .5);
    text(@"Moscow", 435, 78, 174, 13, white, .25);
    for (int j = 0; j < 3; j++) {
        disk(628 + j * 5, 78, 1.3, 0x9c9da1);
    }
    text(@"12°", 435, 125, 99, 31, white, -.12);
    text(@"Thunderstorm", 435, 154, 124, 11, white, .14);
    text(@"Rain chance 90%", 435, 171, 131, 10, 0xbabcc5);
    text(@"Humidity 75%", 435, 186, 123, 10, 0xbabcc5);
    polygon({{596, 150}, {610, 150}, {604, 160}, {611, 160}, {594, 181}, {598, 166}, {590, 166}},
            0xffb52c);
    disk(616, 140, 17, 0xc4c9d6);
    disk(598, 131, 21, 0xf6f8ff);
    disk(578, 141, 16, 0xf6f8ff);
    box(NSMakeRect(579, 139, 32, 18), 6, 0xf6f8ff);
    selectedTitle(NSMakeRect(73, 13, 204, 20), false);
}
} // namespace dash
} // namespace preview
