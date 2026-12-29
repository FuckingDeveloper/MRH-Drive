// SPDX-License-Identifier: MPL-2.0
// Optional offline art export. Both runtimes consume the same lossless texture.
// Run tools/export_drive.sh from the repository root.
#import <Cocoa/Cocoa.h>
#include <cmath>
#include <initializer_list>

#include "drive_glass.hpp"
#include "nbt/gui/orbit_layout.hpp"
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
void landscape(bool menu, bool list, int recent, NSBitmapImageRep *rep) {
    if (menu) {
        using namespace nbt::gui;
        const NSRect all = NSMakeRect(0, 0, 720, 270);
        [color(0x060712) set];
        NSRectFill(all);
        image(@"tools/macos/art/landscapes.png", CGRectMake(4, 1, 1440, 540),
              NSMakeRect(-ListPan, ListDrop, 720, 270));
        gradient(NSMakeRect(0, ListDrop, 720, 48), 0x060712, 1, 0, 90);
        if (!list) {
            // Keep the mountain ridge behind the heading faint. End before the moving crop.
            gradient(NSMakeRect(0, 0, 720, 54), 0x060712, .12, .8, 90);
            gradient(NSMakeRect(0, 54, 720, 22), 0x060712, .8, 0, 90);
        }
        gradient(NSMakeRect(0, 177, 720, 93), 0x040411, 0, .98, 90);
        gradient(NSMakeRect(225, 0, 310, 270), 0x060712, 0, 1, 0);
        gradient(NSMakeRect(535, 0, 185, 270), 0x060712, 1, 1, 0);
        CGContextFlush(NSGraphicsContext.currentContext.CGContext);
        // The app list reserves a row above the glass for its two controls.
        const int top = list ? 45 : 10;
        optics::Plate(rep).lens(279, top, 422, 260 - top, 22, false);
        return;
    }
    NSRect all = NSMakeRect(0, 0, 720, 270);
    image(@"tools/macos/art/landscapes.png", CGRectMake(4, 1, 1440, 540), all);
    gradient(NSMakeRect(0, 0, 245, 270), 0x060612, .81, 0, 0);
    gradient(NSMakeRect(0, 0, 720, 65), 0x060712, .72, 0, 90);
    gradient(NSMakeRect(0, 164, 720, 106), 0x040411, 0, .98, 90);
    gradient(NSMakeRect(425, 0, 295, 270), 0x050616, 0, .53, 0);
    CGContextFlush(NSGraphicsContext.currentContext.CGContext);
    if (recent < 0) {
        return; // No glass, divider or controls behind the idle instruments.
    }
    const nbt::gui::OrbitDock dock(recent);
    optics::Plate(rep).lens(dock.left(), 204, dock.width(), 58, 29, true);
    if (recent) {
        const double divider = (dock.center(2) + dock.center(3)) / 2.;
        gradient(NSMakeRect(divider, 216, .55, 34), 0xffc7ba, .26, .08, 90);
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
int main(int argc, char **argv) {
    const bool list = argc > 1 && !strcmp(argv[1], "list");
    const bool menu = list || (argc > 1 && !strcmp(argv[1], "menu"));
    const bool idle = argc > 1 && !strcmp(argv[1], "idle");
    if (argc > 2 || (argc == 2 && !menu && !idle &&
                     (argv[1][0] < '0' || argv[1][0] > '2' || argv[1][1]))) {
        return 1;
    }
    const int recent = idle ? -1 : menu || argc < 2 ? 0 : argv[1][0] - '0';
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
        landscape(menu, list, recent, rep);
        [NSGraphicsContext setCurrentContext:nil];
        auto png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        return [png writeToFile:(idle   ? @"build/orbit-idle.png"
                                 : list   ? @"build/orbit-list.png"
                                 : menu ? @"build/orbit-menu.png"
                                        : [NSString stringWithFormat:@"build/orbit-%d.png", recent])
                     atomically:YES]
                   ? 0
                   : 1;
    }
}
