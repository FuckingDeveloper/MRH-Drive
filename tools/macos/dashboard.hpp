// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "home.hpp"
#import <Cocoa/Cocoa.h>
#include <algorithm>
#include <cmath>

namespace preview {
namespace dash {
using RGB = uint32_t;
using Rect = NSRect;
using Point = NSPoint;
constexpr RGB white = 0xf7f8fb, black = 0x07080b;
NSColor *ink(RGB rgb, double alpha = 1);
void box(Rect r, double radius, RGB color, double alpha = 1, double stroke = 0);
void disk(double x, double y, double radius, RGB color, double alpha = 1, double stroke = 0);
void line(Point a, Point b, RGB color, double width = 1, double alpha = 1);
void path(std::initializer_list<Point> points, RGB color, double width = 1, double alpha = 1);
enum Art { Road, Stone, City, Storm, Peak, Clouds, Coupe, Planet };
void picture(Art art, Rect frame, double radius = 0, double position = .5, double opacity = 1);
void gradient(Rect r, RGB a, RGB b, double angle = 90, double alpha = 1, double beta = 1);
void shade(Rect r, double radius, RGB color, double alpha = 1, double blur = 12);
void polygon(std::initializer_list<Point> pts, RGB color, double alpha = 1);
void turn(double x, double y, double size, RGB color = white);
void transport(double x, double y, double gap, RGB color = white);
void glyph(int type, double x, double y, double size, RGB color);
void text(NSString *value, double x, double cy, double width, double size, RGB color = white,
          double weight = 0, bool center = false, bool mono = false);
NSString *str(const char *text);
inline Rect horizonPanel() {
    return NSMakeRect(48, 164, 188, 42);
}
struct Deck {
    const nbt::gui::UiView &v;
    const nbt::ui::Palette &c;
    int first, count, active;
    Rect cells[5];
    bool focused(int i) const {
        return v.focus == static_cast<size_t>(first + i);
    }
    NSString *label(int i) const {
        return str(v.items[first + i]);
    }
    void icon(int i, double x, double y, double size) const;
    Rect buttons[2];
    RGB focusColor() const {
        return v.appPicked ? 0xffab47 : c.accent;
    }
    void tools(double left, double y, double gap = 33);
    void indicator();
    void orbit();
    void horizon();
    void shortcuts(double x, double y, double step);
    void sidebar(double y, double gap, bool fullColor);
    void selectedTitle(Rect frame, bool centered = true);

    void cards();
    void minimal();
    void gold();
    void retro();
    void weather();
};
} // namespace dash
} // namespace preview
