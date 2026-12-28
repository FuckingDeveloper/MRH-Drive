// SPDX-License-Identifier: MPL-2.0
// Original mock artwork for the simulator, never shipped with the manager.
#import <Cocoa/Cocoa.h>

namespace {
void line(NSBezierPath *path, CGFloat x, CGFloat y) {
    [path lineToPoint:NSMakePoint(x, y)];
}

void move(NSBezierPath *path, CGFloat x, CGFloat y) {
    [path moveToPoint:NSMakePoint(x, y)];
}

NSData *icon(int index) {
    NSBitmapImageRep *image =
        [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                pixelsWide:256
                                                pixelsHigh:256
                                             bitsPerSample:8
                                           samplesPerPixel:4
                                                  hasAlpha:YES
                                                  isPlanar:NO
                                            colorSpaceName:NSDeviceRGBColorSpace
                                               bytesPerRow:1024
                                              bitsPerPixel:32];
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext
        setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:image]];
    NSColor *ice = [NSColor colorWithDeviceRed:0.91 green:0.96 blue:1.0 alpha:1.0];
    NSColor *cyan = [NSColor colorWithDeviceRed:0.28 green:0.82 blue:1.0 alpha:1.0];
    NSBezierPath *p = [NSBezierPath bezierPath];
    p.lineWidth = 15;
    p.lineJoinStyle = NSLineJoinStyleRound;
    p.lineCapStyle = NSLineCapStyleRound;
    [ice set];
    switch (index) {
    case 0:
        move(p, 36, 47);
        line(p, 128, 220);
        line(p, 220, 47);
        line(p, 128, 97);
        [p closePath];
        [p fill];
        [cyan set];
        [p removeAllPoints];
        move(p, 88, 36);
        line(p, 128, 57);
        line(p, 168, 36);
        break;
    case 1:
        [p appendBezierPathWithRoundedRect:NSMakeRect(21, 51, 214, 154) xRadius:25 yRadius:25];
        [p stroke];
        [p removeAllPoints];
        [cyan set];
        move(p, 54, 123);
        line(p, 87, 123);
        line(p, 109, 170);
        line(p, 140, 86);
        line(p, 163, 137);
        line(p, 180, 123);
        line(p, 202, 123);
        break;
    case 2:
        [p appendBezierPathWithArcWithCenter:NSMakePoint(128, 115)
                                      radius:100
                                  startAngle:214
                                    endAngle:-34
                                   clockwise:YES];
        [p stroke];
        [p removeAllPoints];
        for (int i = 0; i < 5; ++i) {
            double a = i * M_PI / 4;
            move(p, 128 + 70 * cos(a), 115 + 70 * sin(a));
            line(p, 128 + 59 * cos(a), 115 + 59 * sin(a));
        }
        [p stroke];
        [p removeAllPoints];
        [cyan set];
        move(p, 128, 115);
        line(p, 193, 166);
        [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(107, 94, 42, 42)] fill];
        break;
    case 3:
        move(p, 95, 65);
        line(p, 95, 186);
        line(p, 208, 211);
        line(p, 208, 90);
        [p stroke];
        [p removeAllPoints];
        move(p, 95, 154);
        line(p, 208, 179);
        [cyan set];
        [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(37, 34, 65, 52)] fill];
        [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(150, 59, 65, 52)] fill];
        break;
    case 4:
        [p appendBezierPathWithRoundedRect:NSMakeRect(21, 45, 214, 166) xRadius:23 yRadius:23];
        [p stroke];
        [p removeAllPoints];
        move(p, 64, 162);
        line(p, 105, 127);
        line(p, 64, 92);
        [p stroke];
        [p removeAllPoints];
        [cyan set];
        move(p, 136, 92);
        line(p, 191, 92);
        break;
    }
    [p stroke];
    [NSGraphicsContext restoreGraphicsState];
    return [image representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
}

bool folder(NSString *path) {
    return [[NSFileManager defaultManager] createDirectoryAtPath:path
                                     withIntermediateDirectories:YES
                                                      attributes:@{
                                                          NSFilePosixPermissions : @0700
                                                      }
                                                           error:nil];
}
bool writeText(NSString *path, NSString *text) {
    return [text writeToFile:path atomically:YES encoding:NSASCIIStringEncoding error:nil];
}
} // namespace

// Called only for a newly-created, private temporary directory.
bool makeDemo(NSString *root) {
    const char *ids[] = {"android-auto", "diagnostics", "gauges", "media-player", "test"};
    NSString *names[] = {@"Android Auto", @"Diagnostics", @"Gauges", @"Music", @"Test"};
    NSString *record = [NSString
        stringWithFormat:@"NBTSTATE1\nsequence=%020d\nhighwater=%020d\nversion=v1\nsha256=%064d\n",
                         1, 1, 0];
    if (!folder([root stringByAppendingPathComponent:@"manager"]) ||
        !folder([root stringByAppendingPathComponent:@"state/manager"])) {
        return false;
    }
    for (int i = 0; i < 5; ++i) {
        NSString *assets = [NSString stringWithFormat:@"%@/apps/%s/assets/nbt", root, ids[i]];
        NSString *state = [NSString stringWithFormat:@"%@/state/%s", root, ids[i]];
        if (!folder(assets) || !folder(state) ||
            !writeText([state stringByAppendingPathComponent:@"installed"], record) ||
            !writeText([assets stringByAppendingPathComponent:@"name.txt"], names[i]) ||
            ![icon(i) writeToFile:[assets stringByAppendingPathComponent:@"icon.png"]
                       atomically:YES]) {
            return false;
        }
    }
    return true;
}
