// SPDX-License-Identifier: MPL-2.0
// Render once per palette or frame size. LVGL reuses the same opaque image
// when moving focus, with no texture downloads or platform drawing calls.
#include "home.hpp"
#include <algorithm>
#include <cmath>

namespace preview {
namespace {
constexpr int maxWidth = 1920, maxHeight = 720;
uint32_t pixels[maxWidth * maxHeight];
lv_image_dsc_t image;
uint32_t base, deep, accent;
Design painted = Stock;

uint32_t blend(uint32_t from, uint32_t to, float t) {
    t = std::min(1.0f, std::max(0.0f, t));
    uint32_t color = 0xff000000;
    for (int shift = 0; shift <= 16; shift += 8) {
        float a = (from >> shift) & 255;
        float b = (to >> shift) & 255;
        color |= static_cast<uint32_t>(a + t * (b - a) + 0.5f) << shift;
    }
    return color;
}

float glow(float distance) {
    return std::exp(-distance * distance);
}

void paint(const nbt::ui::Palette &c, int w, int h) {
    for (int x = 0; x < w; ++x) {
        const float u = static_cast<float>(x) / w;
        const float left = 0.30f + 0.73f * std::sin(u * 2.95f) + 0.25f * u;
        const float right = 0.17f + 1.18f * std::pow(1 - u, 1.56f);
        const float crest = -0.18f + 1.28f * std::pow(1 - u, 1.85f);
        const float ice = glow((u - 0.08f) * 3.8f);
        const float violet = glow((u - 0.82f) * 2.7f);
        const uint32_t tint = blend(0x5433dc, 0xfd508a, glow((u - 1.07f) * 5.3f));
        for (int y = 0; y < h; ++y) {
            const float v = static_cast<float>(y) / h;
            uint32_t color = blend(c.background, c.deep, v);
            color = blend(color, 0x263e97, 0.60f * glow((v + u - 0.55f) * 1.7f));
            color = blend(color, 0x1269de, ice * glow((v - left) * 2.8f));
            color = blend(color, c.accent, 0.42f * ice * glow((v - left) * 7.5f));
            color = blend(color, 0x0b1c58, 0.80f * std::min(1.0f, 0.5f + (v - left) * h * 0.48f));
            color = blend(color, 0x6744ee, violet * 0.66f * glow((v - crest) * 3.3f));
            color = blend(color, 0x17153a, 0.55f * std::min(1.0f, 0.5f + (v - crest) * h * 0.5f));
            color = blend(color, tint, violet * glow((v - right) * 3.9f));
            color = blend(color, 0x10102b, 0.86f * std::min(1.0f, 0.5f + (v - right) * h * 0.48f));
            color = blend(color, c.deep, 0.78f * glow((v - 1.04f) * 3.25f));
            color = blend(color, 0x040828, 0.46f * glow((v - 0.70f) * 6.5f));
            pixels[y * w + x] = blend(color, c.background, 0.37f * glow(v * 5));
        }
    }
}
} // namespace

const uint32_t *background(const nbt::ui::Palette &c, int w, int h) {
    if (w < 1 || h < 1 || w > maxWidth || h > maxHeight) {
        return nullptr;
    }
    if (image.header.w != w || image.header.h != h || base != c.background || deep != c.deep ||
        accent != c.accent || painted != design()) {
        painted = design();
        if (design() > Apple) {
            landscape(pixels, w, h, design());
        } else {
            paint(c, w, h);
        }
        base = c.background;
        deep = c.deep;
        accent = c.accent;
        image.header.magic = LV_IMAGE_HEADER_MAGIC;
        image.header.cf = LV_COLOR_FORMAT_XRGB8888;
        image.header.w = w;
        image.header.h = h;
        image.header.stride = w * 4;
        image.data_size = w * h * 4;
        image.data = reinterpret_cast<const uint8_t *>(pixels);
    }
    return pixels;
}

bool wallpaper(lv_obj_t *screen, const nbt::ui::Palette &c, int w, int h) {
    if (!background(c, w, h)) {
        return false;
    }
    lv_obj_t *wall = lv_image_create(screen);
    if (!wall) {
        return false;
    }
    lv_image_set_src(wall, &image);
    return true;
}
} // namespace preview
