// SPDX-License-Identifier: MPL-2.0
// Optional offline art export. Both runtimes consume the same lossless texture.
// clang++ -std=c++11 -fobjc-arc -framework Cocoa -framework CoreImage tools/export_orbit.mm -o
// build/export-orbit build/export-orbit && magick build/orbit.png -depth 8 BGRA:- | zstd -18 -f -o
// art/orbit.bgra.zst build/export-orbit menu && magick build/orbit-menu.png -depth 8 BGRA:- | zstd
// -18 -f -o art/orbit-menu.bgra.zst
#import <Cocoa/Cocoa.h>
#import <CoreImage/CoreImage.h>
#include <cmath>
#include <initializer_list>

#include "drive_glass.hpp"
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
// Sample the scene before compositing the glass. Refraction, blur and edge
// illumination are baked at 2x, never computed in the head unit's frame loop.
void frost(NSRect r, double blur) {
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    auto frame = CGBitmapContextCreateImage(ctx);
    CIImage *input = [CIImage imageWithCGImage:frame];
    CIImage *out = [[input imageByClampingToExtent] imageByApplyingFilter:@"CIGaussianBlur"
                                                      withInputParameters:@{
                                                          kCIInputRadiusKey : @(blur)
                                                      }];
    auto region =
        CGRectMake(r.origin.x * 2, 540 - NSMaxY(r) * 2, r.size.width * 2, r.size.height * 2);
    auto patch = [[CIContext contextWithOptions:@{
        kCIContextUseSoftwareRenderer : @YES
    }] createCGImage:out fromRect:region];
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, NSMidX(r), NSMidY(r));
    CGContextScaleCTM(ctx, 1.04, -1.06);
    CGContextDrawImage(ctx, NSMakeRect(-NSWidth(r) / 2, -NSHeight(r) / 2, NSWidth(r), NSHeight(r)),
                       patch);
    CGContextRestoreGState(ctx);
    CGImageRelease(patch);
    CGImageRelease(frame);
}
void ring(double x, double y, double r, double h, double thickness, double alpha) {
    auto ctx = NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, x, y);
    CGContextRotateCTM(ctx, -.37);
    ellipse(0, 0, r, h, 0xffccb9, alpha, thickness);
    CGContextRestoreGState(ctx);
}
void landscape(bool menu, NSBitmapImageRep *rep) {
    if (menu) {
        [color(0x080916) set];
        NSRectFill(NSMakeRect(0, 0, 720, 270));
        image(@"tools/macos/art/landscapes.png", CGRectMake(4, 1, 1440, 540),
              NSMakeRect(0, 0, 720, 270));
        frost(NSMakeRect(0, 0, 720, 270), 32);
        gradient(NSMakeRect(0, 0, 720, 270), 0x060612, .95, .20, 0);
        gradient(NSMakeRect(0, 0, 720, 270), 0x301c32, 0, .25, 57);
        image(@"tools/macos/art/landscapes.png", CGRectMake(4, 1, 1440, 540),
              NSMakeRect(-150, 60, 690, 259));
        gradient(NSMakeRect(0, 60, 540, 84), 0x080916, 1, 0, 90);
        gradient(NSMakeRect(0, 160, 540, 110), 0x070817, 0, .98, 90);
        gradient(NSMakeRect(0, 175, 540, 95), 0x060713, 0, .75, 90);
        gradient(NSMakeRect(194, 0, 346, 270), 0x080916, 0, .54, 0);
        gradient(NSMakeRect(300, 0, 240, 270), 0x080916, 0, 1, 0);
        gradient(NSMakeRect(540, 0, 180, 270), 0x080916, 1, .48, 0);
        gradient(NSMakeRect(0, 0, 540, 60), 0x080916, 1, 1, 0);
        gradient(NSMakeRect(310, 0, 230, 270), 0x50418c, 0, .24, 0);
        gradient(NSMakeRect(540, 0, 180, 270), 0x50418c, .24, 0, 0);
        gradient(NSMakeRect(0, 0, 720, 270), 0x47374f, 0, .18, 22);
        for (int i = 0; i < 180; ++i) {
            double x = fmod(711.29 * i * i + 54, 720.), y = fmod(i * 43.91 + 32, 177.);
            ellipse(x, y, i % 9 ? .36 : .7, i % 9 ? .36 : .7, 0xe4ddff, .35 * (1 - y / 180.));
        }
        CGContextFlush(NSGraphicsContext.currentContext.CGContext);
        optics::Plate(rep).sky();
        optics::Plate(rep).lens(279, 10, 422, 250, 24, false);
        [NSGraphicsContext saveGraphicsState];
        CGContextTranslateCTM(NSGraphicsContext.currentContext.CGContext, 38, 0);
    } else {
        NSRect all = NSMakeRect(0, 0, 720, 270);
        image(@"tools/macos/art/landscapes.png", CGRectMake(4, 1, 1440, 540), all);
        gradient(NSMakeRect(0, 0, 245, 270), 0x060612, .81, 0, 0);
        gradient(NSMakeRect(0, 0, 720, 65), 0x060712, .72, 0, 90);
        gradient(NSMakeRect(0, 164, 720, 106), 0x040411, 0, .98, 90);
        gradient(NSMakeRect(425, 0, 295, 270), 0x050616, 0, .53, 0);
        CGContextFlush(NSGraphicsContext.currentContext.CGContext);
        optics::Plate plate(rep);
        plate.lens(517, 75, 160, 125, 23, false);
        plate.lens(216, 204, 302, 58, 29, true);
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

        gradient(NSMakeRect(393, 216, .55, 34), 0xffffff, .32, .1, 90);
    }
    ellipse(35, 25, 7, 7, 0xf57b68, 1);
    ring(35, 25, 12, 3, .9, 1);
    [@"MRH" drawAtPoint:NSMakePoint(55, 15.5)
         withAttributes:@{
             NSFontAttributeName : [NSFont systemFontOfSize:15 weight:NSFontWeightSemibold],
             NSForegroundColorAttributeName : color(0xfafaff),
             NSKernAttributeName : @(.7)
         }];
    [@"Drive" drawAtPoint:NSMakePoint(96, 15.5)
           withAttributes:@{
               NSFontAttributeName : [NSFont systemFontOfSize:15 weight:NSFontWeightRegular],
               NSForegroundColorAttributeName : color(0xfafaff),
               NSKernAttributeName : @(.25)
           }];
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
        landscape(menu, rep);
        [NSGraphicsContext setCurrentContext:nil];
        auto png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        return
            [png writeToFile:(menu ? @"build/orbit-menu.png" : @"build/orbit.png") atomically:YES]
                ? 0
                : 1;
    }
}
