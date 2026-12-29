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
} // namespace gui
} // namespace nbt
