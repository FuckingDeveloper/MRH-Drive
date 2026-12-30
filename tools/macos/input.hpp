// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "session.hpp"
#import <Cocoa/Cocoa.h>

namespace preview {
inline bool input(Session &s, unichar key, bool down, bool repeated) {
    using namespace nbt::gui;
    if (s.navigation.key(key, down, repeated) || s.drive.key(key, down, repeated)) {
        return true;
    }
    if (s.inside()) {
        if (down) {
            s.guest->key(key, repeated);
        }
        return true;
    }
    if (key == '\t' || key == NSDownArrowFunctionKey || key == 'd' ||
        key == NSRightArrowFunctionKey) {
        if (down) {
            s.ui.press(KeyDown);
        }
    } else if (key == NSBackTabCharacter || key == NSUpArrowFunctionKey || key == 'a' ||
               key == NSLeftArrowFunctionKey) {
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

} // namespace preview
