// SPDX-License-Identifier: MPL-2.0
// Normalized scene coordinates. The wallpaper cache keeps this pass off the input path.
#include "themes.hpp"
#include <algorithm>
#include <cmath>

namespace preview {
namespace {
float sat(float v) {
    return std::max(0.f, std::min(v, 1.f));
}
float smooth(float v) {
    v = sat(v);
    return v * v * (3 - 2 * v);
}
float glow(float x) {
    return 1.f / (1 + x * x);
}
float hash(int x, int y) {
    uint32_t a = x * 0x9e3779b9u + y * 0x85ebca77u;
    a = (a ^ (a >> 16)) * 0x7feb352du;
    a = (a ^ (a >> 15)) * 0x846ca68bu;
    return (a ^ (a >> 16)) / 4294967296.f;
}
float noise(float x, float y) {
    int i = floorf(x), j = floorf(y);
    float u = smooth(x - i), v = smooth(y - j);
    return (1 - v) * ((1 - u) * hash(i, j) + u * hash(i + 1, j)) +
           v * ((1 - u) * hash(i, j + 1) + u * hash(i + 1, j + 1));
}
float cloud(float x, float y) {
    float t = 0;
    for (float a = .53f; a > .011f; a *= .52f) {
        t += a * noise(x, y);
        const float next = 1.89f * x + .86f * y;
        y = 1.89f * y - .86f * x + 14;
        x = next;
    }
    return t;
}
struct Color {
    float r, g, b;
    Color(uint32_t c) : r((c >> 16) & 255), g((c >> 8) & 255), b(c & 255) {
    }
    void tint(Color other, float t) {
        t = sat(t);
        r += (other.r - r) * t;
        g += (other.g - g) * t;
        b += (other.b - b) * t;
    }
    void light(Color other, float t) {
        r += other.r * t;
        g += other.g * t;
        b += other.b * t;
    }
    uint32_t pixel(float grain) {
        return 0xff000000u | (uint32_t(sat((r + grain) / 255) * 255) << 16) |
               (uint32_t(sat((g + grain) / 255) * 255) << 8) |
               uint32_t(sat((b + grain) / 255) * 255);
    }
};
Color orbit(float x, float y) {
    Color c(0x080918);
    c.tint(0x403445, glow((y - .61f) * 4) * glow((x - .59f) * 4));
    float u = x * 1000, v = y * 375;
    if (hash(int(u / 3), int(v / 3)) > .981f) {
        float dx = fmodf(u, 3) - 1.5f, dy = fmodf(v, 3) - 1.5f;
        c.light(0xd0d8ff,
                glow(6 * (dx * dx + dy * dy)) * (.15f + .8f * hash(int(v / 3), int(u / 3))));
    }
    // A banded planet, with a bright crescent and a soft atmospheric limb.
    float a = (x - .734f) * 33.f, b = (y - .278f) * 12.375f;
    float r = sqrtf(a * a + b * b);
    c.light(0xff796b, .14f * glow((r - 1) * 3));
    if (r <= 1) {
        float z = sqrtf(1 - r * r);
        float lat = b - .32f * a - .16f * z;
        float bands = cloud(a * 2, lat * 12) + .08f * sinf(lat * 48);
        float light = sat(-.68f * a - .78f * b + .28f * z);
        c = 0x171526;
        c.tint(0xf47d63, light * bands * 1.35f);
        c.light(0xffd69e, light * light * (.32f + glow((r - 1) * 30) * .6f));
    }
    for (int k = 0; k < 5; k++) {
        float ridge = .54f + .045f * k + .047f * sinf(21 * x + 1.6f * k) + .023f * sinf(51 * x + k);
        ridge -= .17f * glow((x - .39f - .02f * k) * 14) + .13f * glow((x - .83f + .015f * k) * 13);
        float d = y - ridge;
        if (d > 0) {
            c = 0x0b0c1a;
            float relief = cloud(9 * x + 14 * k, 18 * d);
            float slope = .5f + .5f * cosf(27 * x + 2 * k);
            c.light(0x776283, (.45f + .55f * slope) * relief * glow(15 * d));
            c.light(0xff7860, glow((x - .56f) * 10) * glow(d * 26) * (.35f + relief));
            c.light(0x8792ce, glow(115 * d) * .15f);
        }
    }
    if (y > .52f) {
        float t = y - .52f;
        float road = x - .56f - .18f * t + 1.42f * t * t;
        float edge = fabsf(road) - .47f * t;
        float fade = smooth(t * 26);
        if (edge < 0) {
            c.tint(0x101220, .82f * fade);
        }
        c.light(0xff2e24, (glow(120 * edge) * .6f + glow(28 * edge) * .26f) * fade);
        c.light(0xffbeb1, glow(750 * edge) * .85f * fade);
    }
    c.tint(0x060918, .42f * (1 - smooth(x * 2.7f)));
    return c;
}
Color horizon(float x, float y) {
    // Layered, oblique ridges with separate red and blue light sources.
    float u = x + .34f * y, v = .87f * y - .44f * x;
    float field = cloud(u * 6, v * 3);
    float fold = u + .063f * sinf(v * 9 + field * 3) + .09f * (field - .5f);
    float rock = cloud(125 * v, 14 * fold + field);
    fold += .025f * (rock - .5f);
    float edge = fold - .78f;
    float flame = fold - 1.065f;
    float grain = .12f + rock * rock * 2.26f;
    Color c(0x030615);
    c.light(0x162e91, glow((fold - .56f) * 8) * field);
    c.light(0x0731ff, glow(16 * edge) * grain);
    c.light(0x5f9aff, glow(30 * edge) * grain * grain * .42f);
    c.light(0x5023cd, glow(16 * (fold - .91f)) * grain * .19f);
    c.light(0xff2411, glow(flame * 17) * (.32f + rock * 1.24f));
    c.light(0xff6510, glow(flame * 31) * grain * .87f);
    c.light(0x3459ff, glow((fold - 1.22f) * 13) * grain);
    c.tint(0x050711, .88f * (1 - smooth(x * 2.9f)) + .52f * smooth((y - .6f) * 3));
    c.tint(0x040713, .72f * (1 - smooth(y * 5)));
    return c;
}
Color rain(float x, float y) {
    float n = cloud(x * 4.3f + 2.6f, y * 2.4f);
    float mist = cloud(x * 6 + n, 4 * y + n);
    Color c(0x0c101b);
    c.light(0x92a6c1, (.2f + .8f * glow((x - .34f) * 3)) * sat(n * 1.8f - .18f) *
                          (.3f + .7f * mist) * (1 - .7f * y));
    for (int k = 0; k < 2; k++) {
        float u = (x + y * .078f) * (k ? 149 : 80), v = y * (k ? 6 : 3) + 7 * hash(int(u), k);
        float dx = fabsf(u - floorf(u) - .5f);
        float t = v - floorf(v);
        if (t < .25f && hash(int(u), int(v) + k * 17) > .72f) {
            c.light(0xbcdfff, glow(dx * (k ? 9 : 26)) * sinf(t * 12.566f) * (k ? .13f : .33f));
        }
    }
    return c;
}
} // namespace
void landscape(uint32_t *pixels, int w, int h, Design d) {
    const auto &p = colors(d);
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            float x = float(i) / w, y = float(j) / h;
            Color c(p.background);
            c.tint(p.deep, y);
            if (d == Orbit) {
                c = orbit(x, y);
            }
            if (d == Horizon) {
                c = horizon(x, y);
            }
            if (d == Nimbus) {
                c = rain(x, y);
            }
            if (d == Aurum) {
                c = 0x050505;
                c.light(0xaf6b27, .23f * glow((y - .46f) * 5) * glow((x - .5f) * 5));
                c.light(0xffbb60, .2f * glow((y - .44f) * 250) * glow((x - .5f) * 3));
            }
            if (d == Vector84) {
                c.light(0xf4660a, .055f * glow((x - .46f) * 4));
                if (j % 4 == 0) {
                    c.tint(0x010000, .44f);
                }
            }
            pixels[j * w + i] = c.pixel((hash(i, j) - .5f) * (d == Mint ? 0 : 4));
        }
    }
}
} // namespace preview
