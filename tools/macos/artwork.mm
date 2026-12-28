// SPDX-License-Identifier: MPL-2.0
#import "dashboard.hpp"

namespace preview {
namespace dash {
namespace {
// Keep decoded texture sheets alive for the lifetime of the preview. All crops
// use the original pixel space, independent of Cocoa backing scale.
CGImageRef source(Art art) {
    static NSBitmapImageRep *sheets[3];
    int i = art <= Stone ? 0 : art <= Storm ? 1 : 2;
    if (!sheets[i]) {
        NSString *file = @[ @"landscapes", @"city", @"media" ][i];
        NSString *path = [NSString stringWithFormat:@"tools/macos/art/%@.png", file];
        NSData *bytes = [NSData dataWithContentsOfFile:path];
        if (bytes) {
            sheets[i] = [NSBitmapImageRep imageRepWithData:bytes];
        }
        if (!sheets[i]) {
            fprintf(stderr, "Missing dashboard art: %s\n", path.UTF8String);
        }
    }
    return sheets[i].CGImage;
}
} // namespace
void picture(Art art, Rect frame, double radius, double position, double opacity) {
    auto src = source(art);
    if (!src) {
        return;
    }
    const double w = CGImageGetWidth(src) / (art >= Peak ? 2. : 1.), h = CGImageGetHeight(src) / 2.;
    double x = art == Clouds || art == Planet ? w : 0;
    double y = art == Stone || art == Storm || art == Coupe || art == Planet ? h : 0;
    const double scale = std::max(NSWidth(frame) / (w - 4), NSHeight(frame) / (h - 4));
    const double sw = NSWidth(frame) / scale, sh = NSHeight(frame) / scale;
    auto clip = CGImageCreateWithImageInRect(
        src, CGRectMake(x + (w - sw) * position, y + (h - sh) * .5, sw, sh));
    if (!clip) {
        return;
    }
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    [[NSBezierPath bezierPathWithRoundedRect:frame xRadius:radius yRadius:radius] addClip];
    CGContextSetInterpolationQuality(ctx, kCGInterpolationHigh);
    CGContextSetAlpha(ctx, opacity);
    CGContextTranslateCTM(ctx, NSMinX(frame), NSMaxY(frame));
    CGContextScaleCTM(ctx, 1, -1);
    CGContextDrawImage(ctx, NSMakeRect(0, 0, NSWidth(frame), NSHeight(frame)), clip);
    CGContextRestoreGState(ctx);
    CGImageRelease(clip);
}
void gradient(Rect r, RGB a, RGB b, double angle, double alpha, double beta) {
    [[[NSGradient alloc] initWithStartingColor:ink(a, alpha)
                                   endingColor:ink(b, beta)] drawInRect:r angle:angle];
}
void shade(Rect r, double radius, RGB color, double alpha, double blur) {
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextSetShadowWithColor(ctx, CGSizeMake(0, -2), blur, ink(0, .65).CGColor);
    box(r, radius, color, alpha);
    CGContextRestoreGState(ctx);
}
void polygon(std::initializer_list<Point> pts, RGB color, double alpha) {
    auto *p = [NSBezierPath bezierPath];
    for (auto pt : pts) {
        if (p.elementCount) {
            [p lineToPoint:pt];
        } else {
            [p moveToPoint:pt];
        }
    }
    [p closePath];
    [ink(color, alpha) set];
    [p fill];
}
void turn(double x, double y, double size, RGB color) {
    path({{x - size * .26, y + size * .5},
          {x - size * .26, y - size * .18},
          {x - size * .18, y - size * .26},
          {x + size * .28, y - size * .26}},
         color, size * .15);
    polygon(
        {{x + size * .08, y - size * .53}, {x + size * .48, y - size * .26}, {x + size * .08, y}},
        color);
}
void transport(double x, double y, double gap, RGB color) {
    for (double d : {-1., 1.}) {
        double m = x + gap * d;
        for (int i = 0; i < 2; ++i) {
            double a = m + (i * 4 - 4) * d;
            polygon({{a, y - 4}, {a, y + 4}, {a + d * 5, y}}, color);
        }
    }
    polygon({{x - 3, y - 5}, {x - 3, y + 5}, {x + 5, y}}, color);
}
} // namespace dash
void landscape(uint32_t *pixels, int w, int h, Design d) {
    using namespace dash;
    std::fill_n(pixels, w * h, 0xff000000u | colors(d).deep);
    auto cs = CGColorSpaceCreateDeviceRGB();
    if (!cs) {
        return;
    }
    auto ctx = CGBitmapContextCreate(
        pixels, w, h, 8, w * 4, cs,
        kCGBitmapByteOrder32Little | static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst));
    CGColorSpaceRelease(cs);
    if (!ctx) {
        return;
    }
    [NSGraphicsContext saveGraphicsState];
    CGContextTranslateCTM(ctx, 0, h);
    CGContextScaleCTM(ctx, w / 720., -h / 270.);
    [NSGraphicsContext
        setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES]];
    Rect full = NSMakeRect(0, 0, 720, 270);
    switch (d) {
    case Horizon:
        picture(Stone, full);
        gradient(full, 0x040614, 0x040614, 0, .8, 0);
        gradient(NSMakeRect(0, 0, 720, 50), 0x060817, 0x05070d, 90, .58, 0);
        break;
    case Orbit:
        picture(Road, full);
        gradient(NSMakeRect(0, 170, 720, 100), 0x03020a, 0x040509, 90, 0, .86);
        break;
    case Nimbus:
        picture(Storm, full);
        gradient(full, 0x12141f, 0x0b0d13, 90, .38, .55);
        break;
    case Slate:
        gradient(full, 0x282932, 0x14151d, 75);
        break;
    case Aurum:
        gradient(full, 0x110b06, 0x000000, 20);
        for (double r = 120; r >= 8; r -= 4) {
            disk(217, 118, r, 0x764618, .009);
        }
        break;
    case Vector84:
        gradient(full, 0x200f19, 0x0c0912, 90);
        break;
    default:
        box(full, 0, 0);
        break;
    }
    [NSGraphicsContext restoreGraphicsState];
    CGContextRelease(ctx);
}

// Fixed-size cache for the eight chooser tiles. Keep the backing storage alive
// until LVGL is finished drawing, including during a keyboard transition.
const lv_image_dsc_t *thumbnail(int index, int w, int h) {
    constexpr int maxWidth = 512, maxHeight = 192;
    static uint32_t pixels[Designs][maxWidth * maxHeight];
    static lv_image_dsc_t images[Designs];
    static NSBitmapImageRep *sheet;
    if (index < 0 || index >= Designs || w < 1 || w > maxWidth || h < 1 || h > maxHeight) {
        return nullptr;
    }
    auto &tile = images[index];
    if (tile.header.w == w && tile.header.h == h) {
        return &tile;
    }
    if (!sheet) {
        NSData *bytes = [NSData dataWithContentsOfFile:@"tools/macos/art/thumbnails.png"];
        if (bytes) {
            sheet = [NSBitmapImageRep imageRepWithData:bytes];
        }
    }
    CGImageRef src = sheet.CGImage;
    if (!src) {
        return nullptr;
    }
    size_t height = CGImageGetHeight(src) / Designs;
    auto cut = CGImageCreateWithImageInRect(
        src, CGRectMake(0, index * height, CGImageGetWidth(src), height));
    if (!cut) {
        return nullptr;
    }
    auto cs = CGColorSpaceCreateDeviceRGB();
    auto ctx =
        cs ? CGBitmapContextCreate(pixels[index], w, h, 8, w * 4, cs,
                                   kCGBitmapByteOrder32Little |
                                       static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst))
           : nullptr;
    if (cs) {
        CGColorSpaceRelease(cs);
    }
    if (!ctx) {
        CGImageRelease(cut);
        return nullptr;
    }
    CGContextSetInterpolationQuality(ctx, kCGInterpolationHigh);
    CGRect frame = CGRectMake(0, 0, w, h);
    CGContextClearRect(ctx, frame);
    auto clip = CGPathCreateWithRoundedRect(frame, h * .1, h * .1, nullptr);
    if (clip) {
        CGContextAddPath(ctx, clip);
        CGContextClip(ctx);
        CGPathRelease(clip);
    }
    CGContextDrawImage(ctx, frame, cut);
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext
        setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:NO]];
    dash::gradient(CGRectMake(0, 0, w, h * .58), 0x06080e, 0x06080e, 90, 1, 0);
    [NSGraphicsContext restoreGraphicsState];
    CGContextRelease(ctx);
    CGImageRelease(cut);
    tile.header.magic = LV_IMAGE_HEADER_MAGIC;
    tile.header.cf = LV_COLOR_FORMAT_ARGB8888;
    tile.header.w = w;
    tile.header.h = h;
    tile.header.stride = w * 4;
    tile.data_size = w * h * 4;
    tile.data = reinterpret_cast<const uint8_t *>(pixels[index]);
    return &tile;
}
} // namespace preview
