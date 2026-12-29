// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/orbit.hpp"
#include "orbit_layer.hpp"
#include <string.h>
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
const unsigned char listTexture[] = {
#include "orbit-list.inc"
};
const unsigned width = 1440, height = 540;

// The texture is prepared offline as native opaque BGRX. The standard
// icon decoder's 1 MiB allocation limit remains untouched.
lv_draw_buf_t *decode(OrbitArt art) {
    auto *buf = lv_draw_buf_create(width, height, LV_COLOR_FORMAT_XRGB8888, width * 4);
    if (!buf) {
        return NULL;
    }
    const size_t size = width * height * 4;
    const auto *pixels = art == HomeArt ? texture : art == ListArt ? listTexture : menuTexture;
    const size_t bytes = art == HomeArt   ? sizeof(texture)
                         : art == ListArt ? sizeof(listTexture)
                                          : sizeof(menuTexture);
    if (ZSTD_decompress(buf->data, size, pixels, bytes) != size) {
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

const lv_image_dsc_t *orbitTexture(unsigned w, unsigned h, OrbitArt art) {
    static OrbitArt cachedArt;
    static lv_image_dsc_t image;
    static lv_draw_buf_t *cache;
    if (w < 640 || h < 240 || w > 1920 || h > 720) {
        return NULL;
    }
    if (!cache || cachedArt != art || image.header.w != w || image.header.h != h) {
        if (cache) {
            lv_draw_buf_destroy(cache);
            cache = NULL;
        }
        cachedArt = art;
        auto *src = decode(art);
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

// Project a turn onto the lit hemisphere. The rings and the halo stay in
// screen space. A travelling band of light catches the moving cloud layers.
const lv_image_dsc_t *planetImage(const lv_image_dsc_t &scene, const lv_area_t &area, unsigned tone,
                                  const UiView::Planet &pose) {
    static OrbitLayer layer;
    static UiView::Planet last;
    static unsigned previous;
    if (!layer.resize(scene, area)) {
        return NULL;
    }
    if (layer.valid && tone == previous && !memcmp(&pose, &last, sizeof pose)) {
        return &layer.image;
    }
    last = pose;
    previous = tone;
    layer.valid = true;
    int matrix[3][3] = {};
    static const int channels[6][3] = {{0, 1, 2}, {1, 2, 0}, {2, 1, 0},
                                       {1, 0, 2}, {2, 0, 1}, {0, 2, 1}};
    for (unsigned i = 0; i < 6; ++i) {
        int weight = pose.arc ? pose.mix[i] : (i == tone ? 255 : 0);
        for (int c = 0; c < 3; ++c) {
            matrix[c][channels[i][c]] += weight;
        }
    }
    const int w = layer.image.header.w, h = layer.image.header.h;
    const int pulse = pose.arc * (255 - pose.arc) / 64;
    for (int j = 0; j < h; ++j) {
        auto *dst = layer.buffer->data + j * layer.image.header.stride;
        auto *row = scene.data + (j + area.y1) * scene.header.stride + area.x1 * 4;
        const int y = (2 * j + 1) * 108 / h - 108;
        for (int i = 0; i < w; ++i, dst += 4) {
            const int x = (2 * i + 1) * 108 / w - 108;
            int r2 = x * x + y * y, alpha = clampByte((108 * 108 - r2) / 9);
            int depth = clampByte((84 * 84 - r2) / 28);
            int mask = clampByte((38 - y - x * 2 / 5) * 17);
            int turn = depth * mask / 255 * pulse / 255;
            // Sample subpixel longitudes. Ease back under the fading terminator.
            int u = i * 256 + (128 - pose.arc) * turn / 4 * w / 216;
            if (u < 0 || u > (w - 1) * 256) {
                u = i * 256;
            }
            auto *src = row + 4 * (u / 256);
            int fx = u % 256;
            int sample[3];
            for (int c = 0; c < 3; ++c) {
                sample[c] = fx ? (src[c] * (256 - fx) + src[4 + c] * fx) / 256 : src[c];
            }
            int d = x + y / 4 - (pose.arc - 128) * 3 / 4;
            int glint = clampByte(255 - d * d / 6) * turn / 255;
            for (int c = 0; c < 3; ++c) {
                auto *m = matrix[c];
                int ink = (sample[0] * m[0] + sample[1] * m[1] + sample[2] * m[2] + 127) / 255;
                int value = (sample[c] * (255 - alpha) + ink * alpha) / 255;
                dst[c] = static_cast<unsigned char>(clampByte(value + glint * (50 + value) / 480));
            }
            dst[3] = 255;
        }
    }
    return &layer.image;
}
} // namespace gui
} // namespace nbt
