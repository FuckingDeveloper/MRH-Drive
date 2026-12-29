// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/orbit.hpp"
#include <zstd.h>

namespace nbt {
namespace gui {
namespace {
const unsigned char texture[] = {
#include "orbit.inc"
};
const unsigned char menuTexture[] = {
#include "orbit-menu.inc"
};
const unsigned width = 1440, height = 540;

// The texture is prepared offline as native opaque BGRX. The standard
// icon decoder's 1 MiB allocation limit remains untouched.
lv_draw_buf_t *decode(bool menu) {
    auto *buf = lv_draw_buf_create(width, height, LV_COLOR_FORMAT_XRGB8888, width * 4);
    if (!buf) {
        return NULL;
    }
    const size_t size = width * height * 4;
    if (ZSTD_decompress(buf->data, size, menu ? menuTexture : texture,
                        menu ? sizeof(menuTexture) : sizeof(texture)) != size) {
        lv_draw_buf_destroy(buf);
        return NULL;
    }
    return buf;
}

struct Axis {
    unsigned a, b, frac;
    Axis(unsigned i, unsigned size, unsigned source) {
        const unsigned pos = (2 * i + 1) * source * 128 / size;
        const unsigned fixed = pos > 128 ? pos - 128 : 0;
        a = fixed >> 8;
        b = a + 1 < source ? a + 1 : a;
        frac = fixed & 255;
    }
    unsigned mix(unsigned left, unsigned right) const {
        return (256 - frac) * left + frac * right;
    }
};
lv_draw_buf_t *convert(lv_draw_buf_t *src, unsigned w, unsigned h) {
    if (w == width && h == height) {
        return src;
    }
    auto *out = lv_draw_buf_create(w, h, LV_COLOR_FORMAT_XRGB8888, LV_STRIDE_AUTO);
    if (out) {
        for (unsigned y = 0; y < h; ++y) {
            Axis v(y, h, height);
            const auto *a = src->data + v.a * width * 4;
            const auto *b = src->data + v.b * width * 4;
            auto *dst = out->data + y * out->header.stride;
            for (unsigned x = 0; x < w; ++x, dst += 4) {
                Axis u(x, w, width);
                for (unsigned c = 0; c < 3; ++c) {
                    unsigned l = u.a * 4 + c, r = u.b * 4 + c;
                    dst[c] = static_cast<unsigned char>(
                        (v.mix(u.mix(a[l], a[r]), u.mix(b[l], b[r])) + 32768) >> 16);
                }
                dst[3] = 255;
            }
        }
    }
    lv_draw_buf_destroy(src);
    return out;
}
} // namespace

const lv_image_dsc_t *orbitTexture(unsigned w, unsigned h, bool menu) {
    static bool cachedMenu;
    static lv_image_dsc_t image;
    static lv_draw_buf_t *cache;
    if (w < 640 || h < 240 || w > 1920 || h > 720) {
        return NULL;
    }
    if (!cache || cachedMenu != menu || image.header.w != w || image.header.h != h) {
        if (cache) {
            lv_draw_buf_destroy(cache);
            cache = NULL;
        }
        cachedMenu = menu;
        auto *src = decode(menu);
        if (!src) {
            return NULL;
        }
        cache = convert(src, w, h);
        if (!cache) {
            return NULL;
        }
        image.header = cache->header;
        image.header.flags = 0;
        image.header.cf = LV_COLOR_FORMAT_XRGB8888;
        image.data_size = cache->data_size;
        image.data = cache->data;
    }
    return &image;
}

// One reusable crop, recoloured only on selection or resolution changes.
// The luminance detail, foreground rings and original rim light survive.
const lv_image_dsc_t *planetImage(const lv_image_dsc_t &scene, const lv_area_t &area,
                                  unsigned tone) {
    static lv_draw_buf_t *buf;
    static lv_image_dsc_t image;
    static unsigned previous, sourceWidth, sourceHeight;
    if (!scene.data || area.x1 < 0 || area.y1 < 0 || area.x2 < area.x1 || area.y2 < area.y1 ||
        area.x2 >= static_cast<int>(scene.header.w) ||
        area.y2 >= static_cast<int>(scene.header.h)) {
        return NULL;
    }
    const unsigned w = static_cast<unsigned>(area.x2 - area.x1 + 1),
                   h = static_cast<unsigned>(area.y2 - area.y1 + 1);
    if (buf && (image.header.w != w || image.header.h != h)) {
        lv_draw_buf_destroy(buf);
        buf = NULL;
    }
    if (buf && previous == tone && sourceWidth == scene.header.w &&
        sourceHeight == scene.header.h) {
        return &image;
    }
    if (!buf) {
        buf = lv_draw_buf_create(w, h, LV_COLOR_FORMAT_XRGB8888, LV_STRIDE_AUTO);
    }
    if (!buf) {
        return NULL;
    }
    previous = tone;
    sourceWidth = scene.header.w;
    sourceHeight = scene.header.h;
    for (unsigned y = 0; y < h; ++y) {
        auto *dst = buf->data + y * buf->header.stride;
        const auto *src = scene.data + (static_cast<unsigned>(area.y1) + y) * scene.header.stride +
                          static_cast<unsigned>(area.x1) * 4;
        for (unsigned x = 0; x < w; ++x, src += 4, dst += 4) {
            int a = int(216 * x / w) - 108, b = int(216 * y / h) - 108;
            int t = (108 * 108 - a * a - b * b) / 6;
            t = t < 0 ? 0 : t > 256 ? 256 : t;
            const int blue = src[0], green = src[1], red = src[2];
            const int colors[][3] = {{blue, green, red}, {green, red, blue}, {red, green, blue},
                                     {green, blue, red}, {red, blue, green}, {blue, red, green}};
            for (int c = 0; c < 3; ++c) {
                dst[c] = static_cast<unsigned char>(((256 - t) * src[c] + t * colors[tone % 6][c]) /
                                                    256);
            }
            dst[3] = 255;
        }
    }
    image.header = buf->header;
    image.header.flags = 0;
    image.data_size = buf->data_size;
    image.data = buf->data;
    return &image;
}
} // namespace gui
} // namespace nbt
