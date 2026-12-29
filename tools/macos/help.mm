// SPDX-License-Identifier: MPL-2.0
#import "help.hpp"
#include "home.hpp"
#include "nbt/model/theme.hpp"

namespace {
using namespace nbt::gui;
constexpr CGFloat width = 324, height = 445;

NSString *string(const char *text) {
    return [NSString stringWithUTF8String:text] ?: @"";
}

NSString *selection(const UiView &v) {
    if (v.modal.shown) {
        return v.modal.focus < v.modal.itemCount ? string(v.modal.items[v.modal.focus])
                                                 : string(v.modal.text);
    }
    if (v.appViewSelector && v.focus >= v.appTiles) {
        if (v.focus == v.appTiles) {
            return @"Настройки";
        }
        return v.appGrid ? @"Перейти к списку" : @"Перейти к плиткам";
    }
    if (v.focus < v.itemCount) {
        return string(v.items[v.focus]);
    }
    return v.lineCount ? string(v.lines[0]) : string(screenName(v.screen));
}

NSString *tip(const UiView &v) {
    if (v.orbitIdle) {
        return @"Нажми стрелку, Enter или щёлкни мышью, чтобы вернуть меню.";
    }
    if (v.busy || v.spinner) {
        return @"Дождись завершения операции.";
    }
    if (v.modal.shown) {
        return string(v.modal.text);
    }
    if (v.appPicked) {
        return @"Перемещай значок стрелками. Enter сохранит позицию, Esc отменит перенос.";
    }
    if (v.appViewSelector) {
        if (v.focus == v.appTiles) {
            return @"Экран · тема, анимация и язык интерфейса.";
        }
        if (v.focus > v.appTiles) {
            return @"Нажми Enter, чтобы сменить вид меню.";
        }
        if (v.orbit && !v.appGrid) {
            return @"O — настройки и закрепление. Держи O для остановки, Enter для переноса. "
                   @"+/− скорость, G передача, X сигнал.";
        }
        if (v.orbit && v.appGrid) {
            return @"O — настройки и закрепление. +/− скорость, G передача, X сигнал.";
        }
        if (v.appGrid && preview::design() > preview::Apple) {
            return @"Приборы, карта, музыка и погода — демо. Enter открывает выбранный пункт, O — "
                   @"его настройки.";
        }
        return @"O открывает настройки приложения. Удерживай Enter для перестановки.";
    }
    if (v.screen == Choice && v.itemCount == 12 && !strncmp(v.items[0], "apple design", 12)) {
        return @"0 — apple design. Клавиши 1–7 сразу включают новую тему на этом экране.";
    }
    switch (v.screen) {
    case SettingsSections:
        return @"Выбери раздел стрелками или нажми на карточку мышью.";
    case Choice:
    case LanguagePick:
        return @"Enter применяет выбранный вариант. Esc возвращает к настройкам.";
    case Uninstall:
    case PhoneForget:
    case FileDelete:
    case SshConfirm:
    case RestartIdrive:
        return @"Проверь выбранное действие. Для отмены нажми Esc.";
    case PairMethod:
    case Pairing:
    case Phones:
        return @"U имитирует событие телефона. Связи с автомобилем нет.";
    default:
        return @"Нажми Enter для выбора. Вернуться можно и правой кнопкой мыши.";
    }
}

NSTextField *label(NSView *view, CGFloat x, CGFloat y, CGFloat w, CGFloat h, CGFloat size,
                   NSFontWeight weight, NSColor *color, NSString *text) {
    NSTextField *field = [NSTextField labelWithString:text];
    field.frame = NSMakeRect(x, height - y - h, w, h);
    field.font = [NSFont systemFontOfSize:size weight:weight];
    field.textColor = color;
    field.lineBreakMode = NSLineBreakByTruncatingTail;
    [view addSubview:field];
    return field;
}
} // namespace

@implementation PreviewWindow
- (NSRect)constrainFrameRect:(NSRect)frame toScreen:(NSScreen *)screen {
    if (NSIsEmptyRect((screen ?: NSScreen.mainScreen).visibleFrame)) {
        return frame;
    }
    return [super constrainFrameRect:frame toScreen:screen];
}
@end

@implementation PreviewHelp {
    NSTextField *_theme, *_title, *_selection, *_tip;
}
// AppKit can report an empty display during remote or headless preview.
// Do not let its zero-sized bounds pin the panel on top of the launcher.
- (NSRect)constrainFrameRect:(NSRect)frame toScreen:(NSScreen *)screen {
    if (NSIsEmptyRect((screen ?: NSScreen.mainScreen).visibleFrame)) {
        return frame;
    }
    return [super constrainFrameRect:frame toScreen:screen];
}

- (BOOL)canBecomeKeyWindow {
    return NO;
}
- (BOOL)canBecomeMainWindow {
    return NO;
}

- (instancetype)initBeside:(NSWindow *)main {
    self = [super initWithContentRect:NSMakeRect(0, 0, width, height)
                            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                      NSWindowStyleMaskNonactivatingPanel
                              backing:NSBackingStoreBuffered
                                defer:NO];
    if (!self) {
        return nil;
    }
    self.title = @"Подсказки · NBT EVO";
    self.releasedWhenClosed = NO;
    self.tabbingMode = NSWindowTabbingModeDisallowed;
    self.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    self.backgroundColor = [NSColor colorWithRed:0.065 green:0.085 blue:0.14 alpha:1];
    NSView *body = self.contentView;
    body.wantsLayer = YES;
    body.layer.backgroundColor = self.backgroundColor.CGColor;
    NSColor *muted = [NSColor colorWithWhite:1 alpha:0.72];
    NSColor *blue = [NSColor colorWithRed:0.4 green:0.82 blue:1 alpha:1];
    _theme = label(body, 18, 16, 288, 18, 13, NSFontWeightMedium, blue, @"");
    _title = label(body, 18, 39, 288, 29, 22, NSFontWeightSemibold, NSColor.whiteColor, @"");
    _selection = label(body, 18, 72, 288, 21, 15, NSFontWeightMedium, NSColor.whiteColor, @"");
    _tip = label(body, 18, 98, 288, 54, 13, NSFontWeightRegular, muted, @"");
    _tip.lineBreakMode = NSLineBreakByWordWrapping;
    _tip.maximumNumberOfLines = 3;
    NSArray *rows = @[
        @[ @"← ↑ ↓ →", @"Перемещение" ], @[ @"Enter", @"Выбрать" ], @[ @"Esc", @"Назад" ],
        @[ @"O", @"Настройки приложения · закрепление в панели" ], @[ @"0 – 7", @"Выбрать тему" ],
        @[ @"T", @"Штатный вид / своя тема" ], @[ @"S", @"Сохранить кадр" ],
        @[ @"H", @"Скрыть или вернуть окно" ], @[ @"Q", @"Выйти из превью" ]
    ];
    CGFloat top = 156;
    for (NSArray *row in rows) {
        NSView *key = [[NSView alloc] initWithFrame:NSMakeRect(18, height - top - 23, 72, 23)];
        key.wantsLayer = YES;
        key.layer.cornerRadius = 6;
        key.layer.backgroundColor =
            [NSColor colorWithRed:0.17 green:0.19 blue:0.25 alpha:1].CGColor;
        [body addSubview:key];
        label(body, 18, top + 3, 72, 17, 13, NSFontWeightMedium, NSColor.whiteColor, row[0])
            .alignment = NSTextAlignmentCenter;
        label(body, 102, top + 3, 208, 19, 13, NSFontWeightRegular, muted, row[1]);
        top += 31;
    }
    [self arrangeBeside:main];
    return self;
}

// Reserve room once. Toggling help never moves or resizes either window.
- (void)arrangeBeside:(NSWindow *)main {
    NSRect screen = (main.screen ?: NSScreen.mainScreen).visibleFrame;
    if (NSIsEmptyRect(screen)) {
        screen = NSMakeRect(0, 0, 1440, 900);
    }
    const CGFloat gap = 12, margin = 16;
    const CGFloat extra = main.frame.size.height - main.contentView.frame.size.height;
    const NSSize help = self.frame.size;
    const bool side = screen.size.width >= help.width + gap + 2 * margin + 720 ||
                      screen.size.height < help.height + gap + 2 * margin + extra + 270;
    const CGFloat room = screen.size.width - 2 * margin - (side ? help.width + gap : 0);
    const CGFloat space = screen.size.height - 2 * margin - extra - (side ? 0 : help.height + gap);
    const CGFloat ratio = main.contentAspectRatio.width / main.contentAspectRatio.height;
    CGFloat w = fmin(main.contentView.frame.size.width, fmin(room, space * ratio));
    w = fmax(w, main.contentMinSize.width);
    [main setContentSize:NSMakeSize(w, w / ratio)];
    const NSSize m = main.frame.size;
    const CGFloat fullW = side ? m.width + gap + help.width : fmax(m.width, help.width);
    const CGFloat fullH = side ? fmax(m.height, help.height) : m.height + gap + help.height;
    const CGFloat left = round(NSMidX(screen) - fullW / 2), top = round(NSMidY(screen) + fullH / 2);
    [main setFrameTopLeftPoint:NSMakePoint(left, top)];
    [self setFrameTopLeftPoint:NSMakePoint(side ? left + m.width + gap
                                                : NSMidX(screen) - help.width / 2,
                                           side ? top : top - m.height - gap)];
}
- (void)toggle {
    if (self.isVisible) {
        [self orderOut:nil];
    } else {
        [self orderFront:nil];
    }
}
- (void)updateSession:(const preview::Session &)session {
    const auto &v = session.view;
    NSString *name = preview::useHome() ? string(preview::name(preview::design()))
                                        : string(nbt::model::themeName(v.theme));
    NSString *theme =
        [NSString stringWithFormat:@"%@   ·   %d × %d", name, session.width, session.height];
    NSString *title = string(v.modal.shown ? v.modal.title : v.title);
    NSString *item = selection(v), *hint = tip(v);
    if ([_theme.stringValue isEqual:theme] && [_title.stringValue isEqual:title] &&
        [_selection.stringValue isEqual:item] && [_tip.stringValue isEqual:hint]) {
        return;
    }
    _theme.stringValue = theme;
    _title.stringValue = title;
    _selection.stringValue = item;
    _tip.stringValue = hint;
    if (getenv("MRH_TRACE") && self.isVisible) {
        fprintf(stderr, "Help visible: %s / %s / %s\n", name.UTF8String, title.UTF8String,
                item.UTF8String);
    }
}
@end
