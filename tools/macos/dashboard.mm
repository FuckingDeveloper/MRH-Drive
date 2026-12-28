// SPDX-License-Identifier: MPL-2.0
#import "dashboard.hpp"
#include "menus.hpp"
#include "nbt/gui/app_icons.hpp"

namespace preview {
namespace dash {
NSColor *ink(RGB c, double alpha) {
    return [NSColor colorWithDeviceRed:((c >> 16) & 255) / 255.
                                 green:((c >> 8) & 255) / 255.
                                  blue:(c & 255) / 255.
                                 alpha:alpha];
}
void box(Rect r, double radius, RGB color, double alpha, double stroke) {
    NSBezierPath *p = [NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius];
    [ink(color, alpha) set];
    if (stroke) {
        p.lineWidth = stroke;
        [p stroke];
    } else {
        [p fill];
    }
}
void disk(double x, double y, double r, RGB c, double a, double w) {
    box({{x - r, y - r}, {2 * r, 2 * r}}, r, c, a, w);
}
void path(std::initializer_list<Point> pts, RGB c, double w, double a) {
    auto *p = [NSBezierPath bezierPath];
    for (auto pt : pts) {
        if (p.elementCount) {
            [p lineToPoint:pt];
        } else {
            [p moveToPoint:pt];
        }
    }
    [ink(c, a) set];
    p.lineWidth = w;
    p.lineCapStyle = NSLineCapStyleRound;
    p.lineJoinStyle = NSLineJoinStyleRound;
    [p stroke];
}
void line(Point a, Point b, RGB c, double w, double alpha) {
    path({a, b}, c, w, alpha);
}
NSString *str(const char *t) {
    return [NSString stringWithUTF8String:t] ?: @"";
}
void text(NSString *value, double x, double y, double width, double size, RGB c, double weight,
          bool center, bool mono) {
    auto *font = mono ? [NSFont monospacedSystemFontOfSize:size weight:weight]
                      : [NSFont systemFontOfSize:size weight:weight];
    NSMutableParagraphStyle *style = [[NSMutableParagraphStyle alloc] init];
    style.alignment = center ? NSTextAlignmentCenter : NSTextAlignmentLeft;
    style.lineBreakMode = NSLineBreakByTruncatingTail;
    NSDictionary *attrs = @{
        NSFontAttributeName : font,
        NSForegroundColorAttributeName : ink(c),
        NSParagraphStyleAttributeName : style
    };
    const double h = ceil([value sizeWithAttributes:attrs].height);
    [value drawInRect:NSMakeRect(x, y - h / 2, width, h + 1) withAttributes:attrs];
}
void Deck::icon(int i, double x, double y, double size) const {
    const auto *img = nbt::gui::appIconPreview(v.appIcons[first + i]);
    Rect r = NSMakeRect(x - size / 2, y - size / 2, size, size);
    if (!img) {
        box(r, size * .25, c.accent, .18);
        NSString *s = label(i);
        text(s.length ? [s substringWithRange:[s rangeOfComposedCharacterSequenceAtIndex:0]] : @"?",
             r.origin.x, y, size, size * .56, c.accent, .25, true);
        return;
    }
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    auto cs = CGColorSpaceCreateDeviceRGB();
    auto provider = CGDataProviderCreateWithData(nullptr, img->data, img->data_size, nullptr);
    if (!provider || !cs) {
        if (provider) {
            CGDataProviderRelease(provider);
        }
        if (cs) {
            CGColorSpaceRelease(cs);
        }
        return;
    }
    auto image =
        CGImageCreate(img->header.w, img->header.h, 8, 32, img->header.stride, cs,
                      static_cast<CGBitmapInfo>(kCGImageAlphaFirst) | kCGBitmapByteOrder32Little,
                      provider, nullptr, true, kCGRenderingIntentDefault);
    if (image) {
        CGContextSaveGState(ctx);
        CGContextTranslateCTM(ctx, r.origin.x, NSMaxY(r));
        CGContextScaleCTM(ctx, 1, -1);
        CGContextDrawImage(ctx, NSMakeRect(0, 0, size, size), image);
        CGContextRestoreGState(ctx);
        CGImageRelease(image);
    }
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(cs);
}
void Deck::tile(int i, Rect r, double radius) {
    cells[i] = r;
    if (focused(i)) {
        box(r, radius, v.appPicked ? 0xff9638 : c.accent, 1, 1.8);
    }
    if (v.appActive[first + i]) {
        disk(NSMaxX(r) - 10, NSMinY(r) + 10, 2.4, design() == Vector84 ? 0xc7ff80 : 0x61e2ac);
    }
}
void Deck::header() {
    const auto d = design();
    RGB accent = c.accent;
    const bool mono = d == Vector84;
    double x = 22;
    if (d == Horizon) {
        for (auto color : {0x52beff, 0x4141ff, 0xfe3934}) {
            line({x, 26}, {x + 5, 16}, color, 3.8);
            x += 5;
        }
        x += 10;
    }
    text(str(v.title), x, 21, 87, 13, white, .28, false, mono);
    line({x + 92, 16}, {x + 92, 26}, white, .6, .35);
    text(str(name(d)).uppercaseString, x + 104, 21, 133, 10, accent, .28, false, true);
    if (v.appPicked || (v.appControls[0] && v.lineCount)) {
        NSString *status = str(v.lines[0]);
        NSString *prefix = [label(active) stringByAppendingString:@" · "];
        if (!v.appPicked && [status hasPrefix:prefix]) {
            status = [status substringFromIndex:prefix.length];
        }
        text(status, 297, 21, 233, 11, white, .1, true);
    }
    if (v.appTiles > 5) {
        text([NSString stringWithFormat:@"%d / %zu", first / 5 + 1, (v.appTiles + 4) / 5], 552, 21,
             60, 11, accent, .25, true, true);
    }
    for (int k = 0; k < 2; ++k) {
        bool on = v.focus == v.appTiles + (k ? 0 : 1);
        double cx = k ? 681 : 642;
        RGB color = on ? black : white;
        box(NSMakeRect(cx - 15, 6, 30, 30), mono ? 2 : 15, on ? accent : white, on ? 1 : .095);
        if (k) {
            for (int j = 0; j < 8; ++j) {
                double a = j * M_PI / 4;
                line({cx + 5 * cos(a), 21 + 5 * sin(a)}, {cx + 7 * cos(a), 21 + 7 * sin(a)}, color,
                     2);
            }
            disk(cx, 21, 5, color, 1, 2);
        } else {
            for (int j = -1; j <= 1; ++j) {
                double y = 21 + j * 4;
                disk(cx - 6, y, 1, color);
                line({cx - 2, y}, {cx + 6, y}, color, 1.3);
            }
        }
    }
}
void Deck::hero() {
    if (design() == Horizon) {
        text(@"MY APPS", 37, 85, 200, 11, 0xfe725f, .3);
        text(label(active), 35, 119, 380, 34, white, -.24);
        for (int i = 0; i < count; ++i) {
            box(NSMakeRect(38 + 21 * i, 155, 17, 1.8), 0, i == active ? 0x5dc3ff : white,
                i == active ? 1 : .28);
        }
    } else {
        text([NSString stringWithFormat:@"%02d   /   %02zu", first + active + 1, v.appTiles], 36,
             82, 160, 11, c.accent, .24, false, true);
        text(label(active), 34, 114, 332, 33, white, .32);
        line({37, 145}, {91, 145}, c.accent, 2);
        roadster();
    }
    dock();
}
void Deck::dock() {
    auto d = design();
    bool gold = d == Aurum, bmw = d == Horizon, retro = d == Vector84;
    double step = 674. / count;
    if (bmw) {
        box(NSMakeRect(0, 201, 720, 69), 0, 0x02040a, .88);
    }
    for (int i = 0; i < count; ++i) {
        double x = 23 + step * i;
        Rect r = NSMakeRect(x + 3, 207, step - 6, 50);
        bool on = focused(i);
        if (retro || gold) {
            box(r, gold ? 7 : 1, on ? c.accent : c.panel, on ? .17 : .68);
            box(r, gold ? 7 : 1, c.accent, .3, .6);
            text([NSString stringWithFormat:@"%02d", first + i + 1], x + 13, 221, 40, 9, c.accent,
                 .3, false, true);
            text(label(i), x + 12, 240, step - 23, 13, white, .23, false, retro);
        } else {
            if (!bmw || on) {
                box(r, bmw ? 2 : 12, on ? c.highlight : 0x191925, on ? .84 : .74);
            }
            if (bmw && on) {
                box(NSMakeRect(x + 4, 205, step - 8, 2), 1, c.accent);
            }
            icon(i, x + 23, 232, 26);
            text(label(i), x + 43, 232, step - 51, 12, white, .18);
        }
        tile(i, r, gold ? 7 : bmw || retro ? 1 : 12);
    }
}
} // namespace dash
} // namespace preview

namespace nbt {
namespace ui {
namespace page {
int dashboard(PageRenderer::State &s, lv_obj_t *screen, int width, int height) {
    using namespace preview;
    const auto &v = currentView();
    const int n = static_cast<int>(v.appTiles);
    const int active = v.focus < v.appTiles ? static_cast<int>(v.focus) : 0;
    const int first = active / 5 * 5;
    dash::Deck deck{v, s.colors, first, std::min(5, n - first), active - first, {}};
    static uint32_t buffer[1920 * 720];
    static lv_image_dsc_t image;
    const auto *bg = background(s.colors, width, height);
    if (!bg || !deck.count) {
        return -1;
    }
    lv_obj_clean(screen);
    s.target_count = 0;
    memcpy(buffer, bg, width * height * 4);
    auto cs = CGColorSpaceCreateDeviceRGB();
    if (!cs) {
        return -1;
    }
    auto context = CGBitmapContextCreate(
        buffer, width, height, 8, width * 4, cs,
        kCGBitmapByteOrder32Little | static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst));
    CGColorSpaceRelease(cs);
    if (!context) {
        return -1;
    }
    const double sx = width / 720., sy = height / 270.;
    CGContextTranslateCTM(context, 0, height);
    CGContextScaleCTM(context, sx, -sy);
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext
        setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:context flipped:YES]];
    deck.header();
    switch (design()) {
    case Aurum:
        deck.gold();
        break;
    case Slate:
        deck.cards();
        break;
    case Mint:
        deck.minimal();
        break;
    case Nimbus:
        deck.weather();
        break;
    case Vector84:
        deck.retro();
        break;
    default:
        deck.hero();
    }
    [NSGraphicsContext restoreGraphicsState];
    CGContextRelease(context);
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_XRGB8888;
    image.header.w = width;
    image.header.h = height;
    image.header.stride = width * 4;
    image.data_size = width * height * 4;
    image.data = reinterpret_cast<const uint8_t *>(buffer);
    auto *canvas = lv_image_create(screen);
    if (!canvas) {
        return -1;
    }
    lv_image_set_src(canvas, &image);
    auto &d = s.next;
    d.list = area(0, 0, width, height);
    d.rows = deck.count;
    d.first = first;
    s.row_height = height;
    s.rows_in_sight = 1;
    s.target(area(int(627 * sx), int(6 * sy), int(30 * sx), int(30 * sy)), Hit::kTab, 1);
    s.target(area(int(666 * sx), int(6 * sy), int(30 * sx), int(30 * sy)), Hit::kSlot,
             s.p->gear_slot());
    for (int i = 0; i < deck.count; ++i) {
        auto r = deck.cells[i];
        s.target(area(int(NSMinX(r) * sx), int(NSMinY(r) * sy), int(NSWidth(r) * sx),
                      int(NSHeight(r) * sy)),
                 Hit::kSlot, first + i);
    }
    // A single canvas includes both focused artwork and its shortcut.
    d.custom.area = d.list;
    d.custom.key = s.last.custom.key + 1;
    return 0;
}
} // namespace page
} // namespace ui
} // namespace nbt
