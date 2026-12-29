// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/orbit.hpp"

namespace nbt {
namespace gui {
// One reusable, tightly bounded LVGL surface per moving region. The caller
// fills every pixel, including byte four, before handing it to the compositor.
struct OrbitLayer {
    lv_draw_buf_t *buffer;
    lv_image_dsc_t image;
    unsigned width, height;
    bool valid;
    bool resize(const lv_image_dsc_t &scene, const lv_area_t &a) {
        if (!scene.data || a.x1 < 0 || a.y1 < 0 || a.x2 < a.x1 || a.y2 < a.y1 ||
            a.x2 >= static_cast<int>(scene.header.w) || a.y2 >= static_cast<int>(scene.header.h) ||
            scene.header.w > 1920 || scene.header.h > 720) {
            return false;
        }
        unsigned w = static_cast<unsigned>(a.x2 - a.x1 + 1),
                 h = static_cast<unsigned>(a.y2 - a.y1 + 1);
        if (buffer && (image.header.w != w || image.header.h != h)) {
            lv_draw_buf_destroy(buffer);
            buffer = NULL;
        }
        if (width != scene.header.w || height != scene.header.h) {
            valid = false;
        }
        width = scene.header.w;
        height = scene.header.h;
        if (!buffer) {
            valid = false;
            buffer = lv_draw_buf_create(w, h, LV_COLOR_FORMAT_XRGB8888, LV_STRIDE_AUTO);
            if (!buffer) {
                return false;
            }
            image.header = buffer->header;
            image.header.flags = 0;
            image.data_size = buffer->data_size;
            image.data = buffer->data;
        }
        return true;
    }
};
inline int clampByte(int x) {
    return x < 0 ? 0 : x > 255 ? 255 : x;
}
} // namespace gui
} // namespace nbt
