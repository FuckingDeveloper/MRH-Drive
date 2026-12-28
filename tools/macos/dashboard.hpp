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
void roadster();
void text(NSString *value, double x, double cy, double width, double size, RGB color = white,
          double weight = 0, bool center = false, bool mono = false);
NSString *str(const char *text);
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
    void tile(int i, Rect rect, double radius);
    void dock();
    void cards();
    void minimal();
    void gold();
    void retro();
    void weather();
    void hero();
    void header();
};
} // namespace dash
} // namespace preview
