// SPDX-License-Identifier: MPL-2.0
// Original mock artwork for the simulator, never shipped with the manager.
#include "session.hpp"
#import <Cocoa/Cocoa.h>
#include <sys/stat.h>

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
    const unsigned int top[] = {0x57e6ff, 0x55e6bd, 0xffbe55, 0xff7294, 0x535f83, 0x193e59};
    const unsigned int bottom[] = {0x0851fc, 0x00977d, 0xff5221, 0xf31752, 0x14192f, 0x06121c};
    const auto rgb = [](unsigned int color) {
        return [NSColor colorWithDeviceRed:((color >> 16) & 255) / 255.0
                                     green:((color >> 8) & 255) / 255.0
                                      blue:(color & 255) / 255.0
                                     alpha:1];
    };
    NSBezierPath *shape =
        [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(0, 0, 256, 256) xRadius:61 yRadius:61];
    NSGradient *gradient =
        [[NSGradient alloc] initWithStartingColor:rgb(bottom[index]) endingColor:rgb(top[index])];
    [gradient drawInBezierPath:shape angle:85];
    [shape addClip];
    [[NSColor colorWithDeviceWhite:1 alpha:0.38] set];
    shape.lineWidth = 4;
    [shape stroke];
    NSBezierPath *p = [NSBezierPath bezierPath];
    p.lineWidth = 15;
    p.lineJoinStyle = NSLineJoinStyleRound;
    p.lineCapStyle = NSLineCapStyleRound;
    [NSColor.whiteColor set];
    switch (index) {
    case 5: {
        const unsigned int colors[] = {0x65f4cd, 0x5cd2e8, 0x6199ff};
        for (int i = 0; i < 3; ++i) {
            [rgb(colors[i]) set];
            [p removeAllPoints];
            p.lineWidth = 28;
            move(p, 48+i*52, 71);
            line(p, 104+i*52, 185);
            [p stroke];
        }
        break;
    }
    case 0:
        move(p, 54, 64);
        line(p, 128, 206);
        line(p, 202, 64);
        line(p, 128, 103);
        [p closePath];
        [p fill];
        [p stroke];
        [rgb(0x9defff) set];
        [p removeAllPoints];
        move(p, 90, 45);
        line(p, 128, 64);
        line(p, 166, 45);
        p.lineWidth = 11;
        [p stroke];
        break;
    case 1:
        move(p, 31, 122);
        line(p, 78, 122);
        line(p, 108, 197);
        line(p, 144, 61);
        line(p, 171, 149);
        line(p, 187, 122);
        line(p, 225, 122);
        p.lineWidth = 17;
        [p stroke];
        break;
    case 2:
        [p appendBezierPathWithArcWithCenter:NSMakePoint(128, 115)
                                      radius:88
                                  startAngle:214
                                    endAngle:-34
                                   clockwise:YES];
        [p stroke];
        [p removeAllPoints];
        for (int i = 0; i < 5; ++i) {
            double a = i * M_PI / 4;
            move(p, 128 + 62 * cos(a), 115 + 62 * sin(a));
            line(p, 128 + 51 * cos(a), 115 + 51 * sin(a));
        }
        p.lineWidth = 10;
        [p stroke];
        [p removeAllPoints];
        [rgb(0x492039) set];
        move(p, 119, 124);
        line(p, 189, 159);
        line(p, 136, 104);
        [p closePath];
        [p fill];
        [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(111, 98, 34, 34)] fill];
        break;
    case 3:
        move(p, 92, 76);
        line(p, 92, 186);
        line(p, 198, 208);
        line(p, 198, 98);
        p.lineWidth = 15;
        [p stroke];
        [p removeAllPoints];
        move(p, 92, 186);
        line(p, 198, 208);
        line(p, 198, 167);
        line(p, 92, 145);
        [p closePath];
        [p fill];
        [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(39, 44, 60, 54)] fill];
        [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(145, 66, 60, 54)] fill];
        break;
    case 4:
        move(p, 57, 177);
        line(p, 112, 129);
        line(p, 57, 81);
        p.lineWidth = 19;
        [p stroke];
        [p removeAllPoints];
        [rgb(0x7fffd5) set];
        move(p, 138, 79);
        line(p, 202, 79);
        [p stroke];
        break;
    }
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
static bool populate(NSString *root, bool guest) {
    const char *ids[] = {"android-auto", "diagnostics", "gauges", "media-player", "test", "mrh-ecosystem"};
    NSString *names[] = {@"Android Auto", @"Diagnostics", @"Gauges", @"Music", @"Test", @"MRH Ecosystem"};
    NSString *record = [NSString
        stringWithFormat:@"NBTSTATE1\nsequence=%020d\nhighwater=%020d\nversion=v1\nsha256=%064d\n",
                         1, 1, 0];
    if (!folder([root stringByAppendingPathComponent:@"manager"]) ||
        !folder([root stringByAppendingPathComponent:@"state/manager"])) {
        return false;
    }
    for (int i = 0; i < (guest ? 6 : 5); ++i) {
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

bool makeDemo(NSString *root) { return populate(root, false); }

bool prepareDemo(bool guest) {
    if (!getenv("NBT_SIM_ROOT") && !getenv("NBT_SIM_APPS")) {
        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent:@"mrh.XXXXXX"];
        char temp[PATH_MAX];
        if (![root getFileSystemRepresentation:temp maxLength:sizeof(temp)] || !mkdtemp(temp)) {
            return false;
        }
        root = [NSString stringWithUTF8String:temp];
        atexit_b(^{
          [[NSFileManager defaultManager] removeItemAtPath:root error:nil];
        });
        mode_t saved = umask(0077);
        bool ok = populate(root, guest);
        umask(saved);
        std::string apps = "android-auto|Connected,diagnostics,gauges,media-player,test";
        if (guest) apps += ",mrh-ecosystem";
        if (!ok || setenv("NBT_SIM_ROOT", temp, 1) ||
            setenv("NBT_SIM_APPS", apps.c_str(), 1)) {
            fprintf(stderr, "Cannot prepare demo fixtures\n");
            return false;
        }
    }
    return true;
}

bool prepareDemo() { return prepareDemo(false); }

namespace preview {
namespace {
NSString *recordPath(const DisplaySettings &settings, DisplaySettings::Key key) {
    NSString *base = [NSString stringWithUTF8String:settings.directory.c_str()];
    NSString *name = key == DisplaySettings::Theme    ? @"theme"
                     : key == DisplaySettings::Motion ? @"motion"
                                                      : @"language";
    return [base stringByAppendingPathComponent:name];
}
} // namespace
std::string DisplaySettings::read(Key key) const {
    if (directory.empty()) {
        return {};
    }
    // Preview themes have longer codes than the vehicle's theme setting.
    FILE *f = fopen(recordPath(*this, key).fileSystemRepresentation, "rb");
    if (!f) {
        return {};
    }
    char buf[16];
    const size_t n = fread(buf, 1, sizeof buf, f);
    bool valid = feof(f) && !ferror(f) && n >= 2 && n < sizeof buf && buf[n - 1] == '\n' &&
                 !memchr(buf, 0, n);
    fclose(f);
    return valid ? std::string(buf, n - 1) : std::string();
}
bool DisplaySettings::save(Key key, const char *code) const {
    if (directory.empty()) {
        return true;
    }
    NSString *path = recordPath(*this, key);
    if (writeText(path, [NSString stringWithFormat:@"%s\n", code])) {
        return true;
    }
    fprintf(stderr, "Cannot save preview preference %s\n", path.fileSystemRepresentation);
    return false;
}
} // namespace preview
