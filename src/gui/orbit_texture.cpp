// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/orbit.hpp"
#include "orbit_layer.hpp"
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
bool unpack(unsigned frame, unsigned char *dst, size_t size) {
    const unsigned char *p = texture;
    size_t left = sizeof(texture);
    for (unsigned i = 0; i <= frame; ++i) {
        const size_t bytes = ZSTD_findFrameCompressedSize(p, left);
        if (ZSTD_isError(bytes) || !bytes || bytes > left) {
            return false;
        }
        if (i == frame) {
            return ZSTD_decompress(dst, size, p, bytes) == size;
        }
        p += bytes;
        left -= bytes;
    }
    return false;
}

bool home(unsigned char *dst, unsigned recent, bool idle) {
    const size_t top = width * 408 * 4, bottom = width * 132 * 4;
    return recent <= 2 && unpack(0, dst, top) && unpack(idle ? 4 : recent + 1, dst + top, bottom) &&
           (!idle || unpack(5, dst, width * 68 * 4));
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
void sample(const lv_draw_buf_t &src, lv_draw_buf_t &out, unsigned w, unsigned h, unsigned x0,
            unsigned y0, unsigned first) {
    auto row = [&](unsigned i) {
        unsigned y = i < first ? 0u : i - first;
        return src.data + (y < src.header.h ? y : src.header.h - 1u) * src.header.stride;
    };
    for (unsigned y = 0; y < out.header.h; ++y) {
        Axis v(y + y0, h, height);
        const auto *a = row(v.a), *b = row(v.b);
        auto *dst = out.data + y * out.header.stride;
        for (unsigned x = 0; x < out.header.w; ++x, dst += 4) {
            Axis u(x + x0, w, width);
            for (unsigned c = 0; c < 3; ++c) {
                unsigned l = u.a * 4 + c, r = u.b * 4 + c;
                dst[c] = static_cast<unsigned char>(
                    (v.mix(u.mix(a[l], a[r]), u.mix(b[l], b[r])) + 32768) >> 16);
            }
            dst[3] = 255;
        }
    }
}

lv_draw_buf_t *convert(lv_draw_buf_t *src, unsigned w, unsigned h) {
    if (w == width && h == height) {
        return src;
    }
    auto *out = lv_draw_buf_create(w, h, LV_COLOR_FORMAT_XRGB8888, LV_STRIDE_AUTO);
    if (out) {
        sample(*src, *out, w, h, 0, 0, 0);
    }
    lv_draw_buf_destroy(src);
    return out;
}
// Cache only the clean regions under the controls. Both crops are sampled
// in full scene coordinates, including the half-pixel origin used by convert().
struct Patch {
    OrbitLayer layer;
    bool show(lv_obj_t *screen, const lv_image_dsc_t &scene, bool bottom, lv_opa_t opacity) {
        const int w = static_cast<int>(scene.header.w), h = static_cast<int>(scene.header.h);
        const int x = (bottom ? 200 : 550) * w / 720;
        const int y = bottom ? 204 * h / 270 : 0;
        const lv_area_t region = {x, y, w - 1, bottom ? h - 1 : 34 * h / 270};
        if (!layer.resize(scene, region)) {
            return false;
        }
        if (!layer.valid && !fill(region, bottom, w, h)) {
            return false;
        }
        layer.valid = true;
        auto *img = lv_image_create(screen);
        if (!img) {
            return false;
        }
        lv_image_set_src(img, &layer.image);
        lv_obj_set_pos(img, x, y);
        lv_obj_set_style_image_opa(img, opacity, 0);
        return true;
    }
    bool fill(const lv_area_t &region, bool bottom, int w, int h) {
        const unsigned rows = bottom ? 132 : 68;
        auto *tmp = lv_draw_buf_create(width, rows, LV_COLOR_FORMAT_XRGB8888, width * 4);
        if (!tmp) {
            return false;
        }
        const bool ok = unpack(bottom ? 4 : 5, tmp->data, width * rows * 4);
        if (ok) {
            sample(*tmp, *layer.buffer, static_cast<unsigned>(w), static_cast<unsigned>(h),
                   static_cast<unsigned>(region.x1), static_cast<unsigned>(region.y1),
                   bottom ? 408 : 0);
        }
        lv_draw_buf_destroy(tmp);
        return ok;
    }
};
} // namespace

bool fadeOrbitControls(lv_obj_t *screen, const lv_image_dsc_t &scene, unsigned char opacity) {
    static Patch header, dock;
    return header.show(screen, scene, false, opacity) && dock.show(screen, scene, true, opacity);
}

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
