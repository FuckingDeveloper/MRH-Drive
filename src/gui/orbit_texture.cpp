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
const unsigned char listTexture[] = {
#include "orbit-list.inc"
};
const unsigned width = 1440, height = 540;

// Shared 408 rows, three dock strips, then the clean bottom and header.
// Decode directly into the existing scene buffer, including on wake.
bool home(unsigned char *dst, unsigned recent, bool idle) {
    if (recent > 2) {
        return false;
    }
    const size_t top = width * 408 * 4, bottom = width * height * 4 - top;
    const unsigned char *p = texture;
    size_t left = sizeof(texture);
    const unsigned strip = idle ? 4 : recent + 1;
    for (unsigned frame = 0; frame <= strip; ++frame) {
        const size_t bytes = ZSTD_findFrameCompressedSize(p, left);
        if (ZSTD_isError(bytes) || !bytes || bytes > left) {
            return false;
        }
        if (!frame && ZSTD_decompress(dst, top, p, bytes) != top) {
            return false;
        }
        if (frame == strip) {
            if (ZSTD_decompress(dst + top, bottom, p, bytes) != bottom) {
                return false;
            }
            const size_t header = width * 68 * 4;
            return !idle || ZSTD_decompress(dst, header, p + bytes, left - bytes) == header;
        }
        p += bytes;
        left -= bytes;
    }
    return false;
}

lv_draw_buf_t *decode(OrbitArt art, unsigned recent) {
    auto *buf = lv_draw_buf_create(width, height, LV_COLOR_FORMAT_XRGB8888, width * 4);
    if (!buf) {
        return NULL;
    }
    const size_t size = width * height * 4;
    const auto *pixels = art == ListArt ? listTexture : menuTexture;
    const size_t bytes = art == ListArt ? sizeof(listTexture) : sizeof(menuTexture);
    const bool ready = art == HomeArt || art == IdleArt
                           ? home(buf->data, recent, art == IdleArt)
                           : ZSTD_decompress(buf->data, size, pixels, bytes) == size;
    if (!ready) {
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

const lv_image_dsc_t *orbitTexture(unsigned w, unsigned h, OrbitArt art, unsigned recent) {
    static unsigned cachedRecent;
    static OrbitArt cachedArt;
    static lv_image_dsc_t image;
    static lv_draw_buf_t *cache;
    if (w < 640 || h < 240 || w > 1920 || h > 720) {
        return NULL;
    }
    if (!cache || cachedArt != art || cachedRecent != recent || image.header.w != w ||
        image.header.h != h) {
        if (cache) {
            lv_draw_buf_destroy(cache);
            cache = NULL;
        }
        cachedArt = art;
        cachedRecent = recent;
        auto *src = decode(art, recent);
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
