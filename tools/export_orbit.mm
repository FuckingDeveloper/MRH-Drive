// SPDX-License-Identifier: MPL-2.0
// Optional offline art export. Both runtimes consume the same lossless texture.
// clang++ -std=c++11 -fobjc-arc -framework Cocoa tools/export_orbit.mm -o build/export-orbit
// build/export-orbit && magick build/orbit.png -depth 8 BGRA:- | zstd -18 -f -o art/orbit.bgra.zst
// build/export-orbit menu && magick build/orbit-menu.png -depth 8 BGRA:- | zstd -18 -f -o
// art/orbit-menu.bgra.zst
#import <Cocoa/Cocoa.h>
#include <cmath>
#include <initializer_list>

namespace {
NSColor *color(unsigned c, double a = 1) {
    return [NSColor colorWithDeviceRed:(c >> 16) / 255.
                                 green:((c >> 8) & 255) / 255.
                                  blue:(c & 255) / 255.
                                 alpha:a];
}
void gradient(NSRect r, int c, double start, double end, double angle) {
    [[[NSGradient alloc] initWithStartingColor:color(c, start)
                                   endingColor:color(c, end)] drawInRect:r angle:angle];
}
void ellipse(double x, double y, double rx, double ry, int c, double opacity, double stroke = 0) {
    auto p = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x - rx, y - ry, 2 * rx, 2 * ry)];
    [color(c, opacity) set];
    if (stroke) {
        p.lineWidth = stroke;
        [p stroke];
    } else {
        [p fill];
    }
}
void image(NSString *file, CGRect source, CGRect frame) {
    auto data = [NSData dataWithContentsOfFile:file];
    auto sheet = data ? [NSBitmapImageRep imageRepWithData:data] : nil;
    if (!sheet) {
        exit(1);
    }
    auto img = CGImageCreateWithImageInRect(sheet.CGImage, source);
    if (!img) {
        exit(1);
    }
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, NSMinX(frame), NSMaxY(frame));
    CGContextScaleCTM(ctx, 1, -1);
    CGContextSetInterpolationQuality(ctx, kCGInterpolationHigh);
    CGContextDrawImage(ctx, NSMakeRect(0, 0, NSWidth(frame), NSHeight(frame)), img);
    CGContextRestoreGState(ctx);
    CGImageRelease(img);
}
void glass(NSRect r, double radius) {
    auto p = [NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius];
    [NSGraphicsContext saveGraphicsState];
    [p addClip];
    gradient(r, 0x0b0c19, .67, .91, 90);
    gradient(r, 0xb8bdd5, .105, 0, 60);
    [NSGraphicsContext restoreGraphicsState];
    p.lineWidth = .6;
    [color(0xffffff, .2) set];
    [p stroke];
}
void ring(double x, double y, double r, double h, double thickness, double alpha) {
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, x, y);
    CGContextRotateCTM(ctx, -.37);
    ellipse(0, 0, r, h, 0xffccb9, alpha, thickness);
    CGContextRestoreGState(ctx);
}
void landscape(bool menu) {
    if (menu) {
        [color(0x080916) set];
        NSRectFill(NSMakeRect(0, 0, 720, 270));
        image(@"tools/macos/art/landscapes.png", CGRectMake(4, 1, 1440, 540),
              NSMakeRect(-150, 60, 690, 259));
        gradient(NSMakeRect(0, 60, 540, 84), 0x080916, 1, 0, 90);
        gradient(NSMakeRect(0, 160, 540, 110), 0x070817, 0, .98, 90);
        gradient(NSMakeRect(0, 175, 540, 95), 0x060713, 0, .75, 90);
        gradient(NSMakeRect(194, 0, 346, 270), 0x080916, 0, 1, 0);
        gradient(NSMakeRect(314, 0, 226, 270), 0x080916, 0, 1, 0);
        gradient(NSMakeRect(0, 0, 720, 270), 0x47374f, 0, .18, 22);
        for (int i = 0; i < 180; ++i) {
            double x = fmod(711.29 * i * i + 54, 720.), y = fmod(i * 43.91 + 32, 177.);
            ellipse(x, y, i % 9 ? .36 : .7, i % 9 ? .36 : .7, 0xe4ddff, .35 * (1 - y / 180.));
        }
        [NSGraphicsContext saveGraphicsState];
        CGContextTranslateCTM(NSGraphicsContext.currentContext.CGContext, 38, 0);
    } else {
        NSRect all = NSMakeRect(0, 0, 720, 270);
        image(@"tools/macos/art/landscapes.png", CGRectMake(4, 1, 1440, 540), all);
        gradient(NSMakeRect(0, 0, 245, 270), 0x060612, .81, 0, 0);
        gradient(NSMakeRect(0, 0, 720, 65), 0x060712, .72, 0, 90);
        gradient(NSMakeRect(0, 164, 720, 106), 0x040411, 0, .98, 90);
        gradient(NSMakeRect(425, 0, 295, 270), 0x050616, 0, .53, 0);
        glass(NSMakeRect(517, 75, 160, 125), 16);
        for (double r = 64; r > 37; r -= .5) {
            ellipse(597, 88, r, r, 0xf5735c, .007);
        }
        ellipse(597, 88, 52, 52, 0xffb5a0, .18, .6);
        ring(597, 88, 90, 25, .6, .35);
        ring(597, 88, 82, 19, .55, .42);
        [NSGraphicsContext saveGraphicsState];
        auto disc = NSMakeRect(548, 39, 98, 98);
        [[NSBezierPath bezierPathWithOvalInRect:disc] addClip];
        image(@"tools/macos/art/media.png", CGRectMake(630, 630, 620, 620), disc);
        [NSGraphicsContext restoreGraphicsState];
        [NSGraphicsContext saveGraphicsState];
        NSRectClip(NSMakeRect(497, 88, 200, 60));
        ring(597, 88, 90, 25, .65, .25);
        ring(597, 88, 82, 19, .65, .6);
        [NSGraphicsContext restoreGraphicsState];
        for (double r = 7; r >= 1; r -= .2) {
            ellipse(528, 105, r, r, 0xff967e, .045);
        }
        ellipse(528, 105, 1.8, 1.8, 0xffefdb, 1);
        glass(NSMakeRect(218, 207, 284, 52), 23);
    }
    // Orbit insignia and a wide geometric wordmark. No platform font is embedded.
    ellipse(35, 25, 7, 7, 0xf57b68, 1);
    ring(35, 25, 12, 3, .9, 1);
    auto p = [NSBezierPath bezierPath];
    [p appendBezierPathWithOvalInRect:NSMakeRect(57, 20.5, 9, 9)];
    auto segment = [&](double x, double y, double X, double Y) {
        [p moveToPoint:NSMakePoint(x, y)];
        [p lineToPoint:NSMakePoint(X, Y)];
    };
    for (int x : {71, 84}) {
        segment(x, 29.5, x, 20.5);
        segment(x, 20.5, x + 4.4, 20.5);
        [p curveToPoint:NSMakePoint(x + 4.4, 25)
            controlPoint1:NSMakePoint(x + 8, 20.5)
            controlPoint2:NSMakePoint(x + 8, 25)];
        [p lineToPoint:NSMakePoint(x, 25)];
    }
    segment(75, 25, 78, 29.5);
    segment(84, 25, 89, 25);
    [p curveToPoint:NSMakePoint(89, 29.5)
        controlPoint1:NSMakePoint(92.6, 25)
        controlPoint2:NSMakePoint(92.6, 29.5)];
    [p lineToPoint:NSMakePoint(84, 29.5)];
    segment(96, 20.5, 96, 29.5);
    segment(101, 20.5, 109, 20.5);
    segment(105, 20.5, 105, 29.5);
    p.lineWidth = 1.35;
    [color(0xf4f5ff) set];
    [p stroke];
    if (menu) {
        [NSGraphicsContext restoreGraphicsState];
        return;
    }
    // Two control symbols. Selection and hit geometry are owned by LVGL.
    for (double dy : {-4., 0., 4.}) {
        ellipse(651, 21 + dy, 1, 1, 0xffffff, 1);
        NSRectFill(NSMakeRect(654, 20.3 + dy, 10, 1.4));
    }
    ellipse(693, 21, 5, 5, 0xffffff, 1, 2);
    for (int i = 0; i < 8; i++) {
        double t = i * M_PI / 4;
        ellipse(693 + 6 * cos(t), 21 + 6 * sin(t), 1.25, 1.25, 0xffffff, 1);
    }
}
} // namespace
int main(int argc, char **) {
    bool menu = argc > 1;
    @autoreleasepool {
        auto rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                           pixelsWide:1440
                                                           pixelsHigh:540
                                                        bitsPerSample:8
                                                      samplesPerPixel:4
                                                             hasAlpha:YES
                                                             isPlanar:NO
                                                       colorSpaceName:NSDeviceRGBColorSpace
                                                          bytesPerRow:0
                                                         bitsPerPixel:32];
        auto dest = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
        auto ctx = dest.CGContext;
        CGContextTranslateCTM(ctx, 0, 540);
        CGContextScaleCTM(ctx, 2, -2);
        [NSGraphicsContext
            setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES]];
        landscape(menu);
        [NSGraphicsContext setCurrentContext:nil];
        auto png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        return
            [png writeToFile:(menu ? @"build/orbit-menu.png" : @"build/orbit.png") atomically:YES]
                ? 0
                : 1;
    }
}
