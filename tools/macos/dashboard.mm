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
    dash::Deck deck{v, s.colors, first, std::min(5, n - first), active - first, {}, {}};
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
    case Orbit:
        deck.orbit();
        break;
    default:
        deck.horizon();
    }
    deck.indicator();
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
    auto target = [&](NSRect r, Hit::Kind kind, size_t item) {
        s.target(area(int(NSMinX(r) * sx), int(NSMinY(r) * sy), int(NSWidth(r) * sx),
                      int(NSHeight(r) * sy)),
                 kind, item);
    };
    target(deck.buttons[0], Hit::kTab, 1);
    target(deck.buttons[1], Hit::kSlot, s.p->gear_slot());
    for (int i = 0; i < deck.count; ++i) {
        target(deck.cells[i], Hit::kSlot, first + i);
    }
    if (design() == Horizon) {
        target(dash::horizonPanel(), Hit::kSlot, active);
    }
    // A single canvas includes both focused artwork and its shortcut.
    d.custom.area = d.list;
    d.custom.key = s.last.custom.key + 1;
    return 0;
}
} // namespace page
} // namespace ui
} // namespace nbt
