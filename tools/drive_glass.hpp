// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// Offline refraction in the same RGBA bitmap as the artwork. All lengths are
// logical points. Runtime only loads the resulting opaque, shared texture.
namespace optics {
inline double clamp(double t) {
    return std::max(0., std::min(1., t));
}
inline double sq(double x) {
    return x * x;
}
inline double bell(double x, double y) {
    return exp(-sq(x) - sq(y));
}
struct Plate {
    unsigned char *dst;
    std::vector<unsigned char> original;
    explicit Plate(NSBitmapImageRep *rep)
        : dst(rep.bitmapData), original(dst, dst + 1440 * 540 * 4) {
    }
    static int at(int x, int y) {
        return 4 * (1440 * std::max(0, std::min(539, y)) + std::max(0, std::min(1439, x)));
    }
    double sample(double x, double y, int c) const {
        x = 2 * x - .5;
        y = 2 * y - .5;
        int i = int(floor(x)), j = int(floor(y));
        double u = x - i, v = y - j;
        auto p = [&](int a, int b) { return original[at(a, b) + c]; };
        return (1 - v) * ((1 - u) * p(i, j) + u * p(i + 1, j)) +
               v * ((1 - u) * p(i, j + 1) + u * p(i + 1, j + 1));
    }
    // Spill from the sky at the far side of the settings panel.
    void sky() {
        const double blue[] = {43, 42, 94}, warm[] = {137, 55, 62};
        for (int j = 0; j < 540; ++j) {
            for (int i = 440; i < 1440; ++i) {
                const double u = (i - 440.) / 1000., v = j / 540.;
                const double k = v - (.48 + .22 * cos(u * 5.2) - .18 * u);
                double a = clamp(u * 3) *
                           (.34 * bell((u - .64) / .4, (k - .10) / .32) + .37 * exp(-fabs(k) * 18));
                double b = .58 * bell((u - .36) / .3, (k + .08) / .12) +
                           .36 * bell((u - .89) / .26, (k - .70) / .32);
                for (int c = 0; c < 3; ++c) {
                    int pos = at(i, j) + c;
                    dst[pos] = static_cast<unsigned char>(
                        std::min(255., original[pos] + a * blue[c] + b * warm[c]));
                }
            }
        }
    }
    void lens(double left, double top, double width, double height, double r, bool dock) {
        const double white[] = {153, 135, 174}, violet[] = {66, 58, 125}, red[] = {238, 83, 77};
        for (int j = int(top * 2); j < int(2 * (top + height)); ++j) {
            for (int i = int(left * 2); i < int(2 * (left + width)); ++i) {
                const double x = i * .5 + .25, y = j * .5 + .25;
                double u = (x - left) / width, v = (y - top) / height;
                double a = x - left - width * .5, b = y - top - height * .5;
                double dx = fabs(a) - width * .5 + r, dy = fabs(b) - height * .5 + r;
                double ex = std::max(0., dx), ey = std::max(0., dy);
                double len = hypot(ex, ey), d = r - len - std::min(0., std::max(dx, dy));
                if (d < 0) {
                    continue;
                }
                double nx = len > 0 ? copysign(ex / len, a) : 0,
                       ny = len > 0 ? copysign(ey / len, b) : 0;
                double bend = pow(1 - clamp(d / (r * .94)), 3);
                double edge = pow(fabs(.81 * nx + .58 * ny), 6);
                double rim =
                    exp(-sq((d - .30) / .36)) * (.045 + .63 * edge + .22 * bell(u / .17, v / .42));
                double shine = dock ? bell((u - .865) / .14, (v - .158 - .38 * (u - .86)) / .176)
                                    : bell((u - .90) / .10, (v - .18) / .26);
                double caustic = dock ? bell((u - .867) / .147,
                                             (v - .31 - .45 * (u - .86) + 3 * sq(u - .86)) / .045)
                                      : 0;
                double blue = dock ? .39 * bell((u - .19) / .19, (v - .83) / .86) +
                                         .34 * bell((u - .91) / .25, (v - .46) / .85)
                                   : .31 * bell((u - .81) / .26, (v - .75) / .49);
                double glint = dock ? .15 * bell((u - .56) / .091, (v - .55) / .70)
                                    : .17 * bell((u - .12) / .12, (v - .59) / .53);
                for (int c = 0; c < 3; ++c) {
                    const double dist = bend * (14 + c * .48);
                    const double sx = x - a * .037 - nx * dist, sy = y - b * .075 - ny * dist;
                    double value = 0;
                    for (int k = -3; k <= 3; ++k) {
                        for (int m = -3; m <= 3; ++m) {
                            value += sample(sx + k * (.74 + .34 * bend),
                                            sy + m * (.74 + .34 * bend), c) *
                                     (4 - abs(k)) * (4 - abs(m)) / 256;
                        }
                    }
                    double base = value * (width > 400 ? .64 : .93) +
                                  white[c] * (.012 + glint * (width > 400 ? .36 : .58)) +
                                  violet[c] * blue * (width > 400 ? .28 : .70) +
                                  red[c] * (dock ? .18 * bell((u - .55) / .17, v / .60)
                                                 : .15 * bell((u - .19) / .35, (v - .5) / .42));
                    double light =
                        shine * (width > 400 ? .065 : .105) + caustic * .12 + .085 * bend * edge;
                    double glass = base + (white[c] - base) * clamp(light);
                    glass += (white[c] - glass) * rim;
                    int pos = at(i, j) + c;
                    dst[pos] = static_cast<unsigned char>(
                        255 * clamp((original[pos] + (glass - original[pos]) * clamp(d * 2 + .18)) /
                                    255));
                }
            }
        }
    }
};
} // namespace optics
