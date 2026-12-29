// SPDX-License-Identifier: MPL-2.0
#import "help.hpp"
#include "nbt/gui/text.hpp"
#include "nbt/ui/motion.hpp"
#include "session.hpp"
#import <Cocoa/Cocoa.h>
#include <memory>
#include <signal.h>

using preview::Session;
using namespace nbt::gui;

// Frame is little-endian 0xAARRGGBB. Ignore the car's transparency byte.
static NSBitmapImageRep *bitmap(const Session &session) {
    NSBitmapImageRep *image =
        [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                pixelsWide:session.width
                                                pixelsHigh:session.height
                                             bitsPerSample:8
                                           samplesPerPixel:4
                                                  hasAlpha:YES
                                                  isPlanar:NO
                                            colorSpaceName:NSDeviceRGBColorSpace
                                               bytesPerRow:session.width * 4
                                              bitsPerPixel:32];
    unsigned char *out = image.bitmapData;
    if (!out) {
        return nil;
    }
    const auto &p = session.pixels;
    for (size_t i = 0; i < p.size(); i += 4) {
        out[i] = p[i + 2];
        out[i + 1] = p[i + 1];
        out[i + 2] = p[i];
        out[i + 3] = 255;
    }
    return image;
}

static bool save(const Session &session, NSString *path) {
    NSData *png = [bitmap(session) representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if (![png writeToFile:path atomically:YES]) {
        fprintf(stderr, "Cannot save PNG to %s\n", path.fileSystemRepresentation);
        return false;
    }
    printf("%s (%d x %d)\n", path.fileSystemRepresentation, session.width, session.height);
    return true;
}

static bool input(Session &s, unichar key, bool down, bool repeated) {
    if (s.view.showsOrbitRoad() && s.drive.key(key, down, repeated)) {
        return true;
    }
    if (key == NSDownArrowFunctionKey || key == 'd' || key == NSRightArrowFunctionKey) {
        if (down) {
            s.ui.press(KeyDown);
        }
    } else if (key == NSUpArrowFunctionKey || key == 'a' || key == NSLeftArrowFunctionKey) {
        if (down) {
            s.ui.press(KeyUp);
        }
    } else if (key == 'o' || key == ' ' || key == '\r' || key == 3 || key == 'e') {
        const Key button = key == 'o' ? KeyOption : KeySelect;
        if (!repeated) {
            if (down) {
                s.ui.press(button);
            } else {
                s.ui.release(button);
            }
        }
    } else if (key == 27 || key == NSDeleteCharacter || key == 'b') {
        if (down && !repeated) {
            // Let BACK cancel moves and dialogs without quitting from the launcher.
            const bool atHome = s.ui.screen == Apps;
            s.ui.press(KeyBack);
            if (atHome) {
                s.ui.exitRequested = 0;
            }
        }
    } else if (key >= '0' && key <= '7') {
        if (down && !repeated) {
            s.switchTheme(key - '0');
        }
    } else if (key == 't') {
        if (down && !repeated) {
            s.toggleStyle();
        }
    } else if (key == 'm') {
        if (down) {
            s.ui.home();
        }
    } else if (key == 'u') {
        if (down && !repeated) {
            s.upload();
        }
    } else {
        return false;
    }
    return true;
}

// Use a fixed clock so controller polling is reproducible between snapshots.
static bool settle(Session &s, uint64_t &now) {
    for (int i = 0; i < 10; ++i) {
        const int result = s.tick(now);
        if (result < 0 || result == 2) {
            fprintf(stderr, "Menu closed or render failed during snapshot\n");
            return false;
        }
        now += 10;
    }
    return true;
}

static int snapshot(Session &s, const char *path, const char *keys) {
    nbt::ui::set_motion(false); // Capture the final frame, never a partial cursor slide.
    uint64_t now = 10000;
    if (!settle(s, now)) {
        return 1;
    }
    for (; *keys; ++keys) {
        const unichar key = *keys == '<'   ? NSLeftArrowFunctionKey
                            : *keys == '>' ? NSRightArrowFunctionKey
                                           : *keys;
        if (!input(s, key, true, false)) {
            fprintf(stderr, "Unknown key '%c' (use <,>,a,d,e,o,b,m,u,t,0-7,+,-,g,x,v,k,p,r,j,w)\n", *keys);
            return 2;
        }
        input(s, key, false, false);
        if (!settle(s, now)) {
            return 1;
        }
    }
    return save(s, [NSString stringWithUTF8String:path]) ? 0 : 1;
}

static volatile sig_atomic_t stopping;
static void quitPreview(int) {
    stopping = 1;
}

@interface PreviewView : NSView <NSWindowDelegate>
@property(nonatomic, assign) Session *session;
@property(nonatomic, strong) NSBitmapImageRep *image;
@property(nonatomic, strong) PreviewHelp *help;
@property(nonatomic, assign) double wheel;
@property(nonatomic, copy) NSString *mode;
@end

@implementation PreviewView
- (BOOL)acceptsFirstResponder {
    return YES;
}
- (void)drawRect:(NSRect)rect {
    (void)rect;
    [self.image drawInRect:self.bounds];
    if (getenv("MRH_TRACE") && self.image) {
        fprintf(stderr, "Frame drawn: %s\n", self.session->view.title);
    }
}
- (void)refresh:(NSTimer *)timer {
    const int result = stopping ? 2 : self.session->tick();
    if (result == 0 || result == 1) [self.help updateSession:*self.session];
    if (result == 1) {
        const Session &s = *self.session;
        NSString *mode = !s.view.telemetry.simulated ? @"Preview"
                         : currentLanguage() == nbt::model::LangRu ? @"ДЕМО" : @"DEMO";
        if (![self.mode isEqualToString:mode]) {
            self.mode = mode;
            self.window.title = [NSString stringWithFormat:@"NBT EVO   /   %d × %d   ·   %@",
                                                           s.width, s.height, mode];
            if (getenv("MRH_TRACE")) {
                fprintf(stderr, "Window title: %s\n", self.window.title.UTF8String);
            }
        }
        self.image = bitmap(s);
        [self setNeedsDisplay:YES];
        if (getenv("MRH_TRACE")) {
            fprintf(stderr, "Frame ready: %s\n", self.session->view.title);
            [self displayIfNeeded];
        }
    }
    if (result == 2 || result < 0 || !self.image) {
        if (result != 2) {
            fprintf(stderr, "Preview failed to render\n");
        }
        [timer invalidate];
        [NSApp terminate:nil];
    }
}
- (void)windowWillClose:(NSNotification *)note {
    (void)note;
    [NSApp terminate:nil];
}
- (void)windowDidResignKey:(NSNotification *)note {
    (void)note;
    self.session->ui.release(KeySelect);
    self.session->ui.release(KeyOption);
}
- (void)handle:(NSEvent *)event down:(bool)down {
    NSString *chars = event.charactersIgnoringModifiers.lowercaseString;
    if (!chars.length) {
        return;
    }
    const unichar key = [chars characterAtIndex:0];
    if (key == 'q' && down) {
        [NSApp terminate:nil];
    } else if (key == 'h' && down && !event.isARepeat) {
        [self.help toggle];
    } else if (key == 's' && down && !event.isARepeat) {
        save(*self.session, @"build/preview/current.png");
    } else {
        input(*self.session, key, down, down && event.isARepeat);
    }
}
- (void)keyDown:(NSEvent *)event {
    [self handle:event down:true];
}
- (void)keyUp:(NSEvent *)event {
    [self handle:event down:false];
}
- (void)mouseDown:(NSEvent *)event {
    const NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    Session &s = *self.session;
    s.click(static_cast<int>(p.x * s.width / self.bounds.size.width),
            s.height - 1 - static_cast<int>(p.y * s.height / self.bounds.size.height));
}
- (void)mouseUp:(NSEvent *)event {
    (void)event;
    self.session->ui.release(KeySelect);
}
- (void)rightMouseDown:(NSEvent *)event {
    (void)event;
    input(*self.session, 'b', true, false);
}
- (void)scrollWheel:(NSEvent *)event {
    if (event.momentumPhase != NSEventPhaseNone) {
        return;
    }
    self.wheel += event.scrollingDeltaY / (event.hasPreciseScrollingDeltas ? 30.0 : 1.0);
    if (fabs(self.wheel) >= 1.0) {
        self.session->ui.press(self.wheel > 0 ? KeyUp : KeyDown);
        self.wheel = 0;
    }
}
@end

static int window(Session &s) {
    signal(SIGTERM, quitPreview);
    signal(SIGINT, quitPreview);
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    const NSSize screen = NSScreen.mainScreen.visibleFrame.size;
    CGFloat scale = fmin(1.0, fmin(screen.width * 0.9 / s.width, screen.height * 0.8 / s.height));
    if (scale <= 0) {
        scale = 1.0;
    }
    NSRect rect = NSMakeRect(0, 0, s.width * scale, s.height * scale);
    __attribute__((objc_precise_lifetime)) NSWindow *win = [[PreviewWindow alloc]
        initWithContentRect:rect
                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                            NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable
                    backing:NSBackingStoreBuffered
                      defer:NO];
    win.releasedWhenClosed = NO;
    win.tabbingMode = NSWindowTabbingModeDisallowed;
    win.contentAspectRatio = NSMakeSize(s.width, s.height);
    win.contentMinSize = NSMakeSize(s.width / 3.0, s.height / 3.0);
    PreviewView *panel = [[PreviewView alloc] initWithFrame:rect];
    panel.session = &s;
    win.contentView = panel;
    win.delegate = panel;
    [win makeFirstResponder:panel];
    panel.help = [[PreviewHelp alloc] initBeside:win session:s];
    [win makeKeyAndOrderFront:nil];
    [panel.help orderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    [NSTimer scheduledTimerWithTimeInterval:1.0 / 30
                                     target:panel
                                   selector:@selector(refresh:)
                                   userInfo:nil
                                    repeats:YES];
    [NSApp run];
    return 0;
}

bool prepareDemo();

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc != 1 && ((argc != 3 && argc != 4) || strcmp(argv[1], "--snapshot"))) {
            fprintf(stderr, "Usage: mrh-preview [--snapshot OUTPUT.png [KEYS]]\n");
            return 2;
        }
        const bool remember = argc == 1 && !getenv("NBT_SIM_ROOT") && !getenv("NBT_SIM_APPS");
        if (!prepareDemo()) {
            return 1;
        }
        std::unique_ptr<Session> session(new Session());
        if (!session->start()) {
            return 1;
        }
        if (remember) {
            // The disposable app fixtures and deterministic snapshots do not own
            // the interactive user's display and app menu preferences.
            NSString *root = [NSFileManager.defaultManager.currentDirectoryPath
                stringByAppendingPathComponent:@"build/preview/user-state"];
            bool ready = true;
            for (NSString *name in @[ @"manager", @"state/manager" ]) {
                ready = ready &&
                        [NSFileManager.defaultManager
                                  createDirectoryAtPath:[root stringByAppendingPathComponent:name]
                            withIntermediateDirectories:YES
                                             attributes:@{
                                                 NSFilePosixPermissions : @0700
                                             }
                                                  error:nil];
            }
            if (ready) {
                session->restore(root.fileSystemRepresentation);
            } else {
                fprintf(stderr, "Could not create preview settings directory\n");
            }
        }
        if (argc == 1) {
            return window(*session);
        }
        return snapshot(*session, argv[2], argc == 4 ? argv[3] : "");
    }
}
