// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/orbit_layout.hpp"
#include "orbit_layer.hpp"

namespace nbt {
namespace gui {
namespace {
// Fixed point throughout, including wheel angles. One turn = 65536.
int wave(uint32_t phase) {
    int u = static_cast<int>(phase & 32767u) - 16384;
    int a = 4096 - u * u / 65536;
    int s = a * (3174 + a * 922 / 4096) / 4096;
    return phase & 32768u ? -s : s;
}
int magnitude(int x) {
    return x < 0 ? -x : x;
}
int low(int x, int y) {
    return x < y ? x : y;
}
int high(int x, int y) {
    return x > y ? x : y;
}

struct Camera {
    int w, h, pan, drop, dx, dy, sine, cosine, light;
    Camera(int width, int height, uint32_t z, bool list)
        : w(width), h(height), pan(list ? (w * ListPan + 360) / 720 : 0),
          drop(list ? (h * ListDrop + 135) / 270 : 0) {
        // Moving chase camera. Displace body, tyres and contact shadow together.
        dx = w * (wave(z / 8) * 3 + wave(z / 2) / 3) / 11520;
        dy = h * (wave(z / 2) + wave(z * 2) / 3) / 10800;
        uint32_t angle = z * 15 / 2; // 15 wheel revolutions in 32 metres
        sine = wave(angle);
        cosine = wave(angle + 16384);
        light = static_cast<int>((z / 256) & 255u);
    }

    // Subpixel coordinates in the original plate, in 1/256 physical pixels.
    void sample(const lv_image_dsc_t &scene, unsigned char *out, int x, int y) const {
        const int stride = scene.header.stride;
        auto *p = scene.data + (y / 256) * stride + (x / 256) * 4;
        const int a = x & 255, b = y & 255;
        for (int c = 0; c < 3; ++c) {
            int t = p[c] * (256 - a) + p[c + 4] * a;
            int k = p[c + stride] * (256 - a) + p[c + stride + 4] * a;
            out[c] = static_cast<unsigned char>(((256 - b) * t + b * k + 32768) / 65536);
        }
    }

    // Inverse projection of the two alloy rims in the rear three-quarter view.
    void wheel(int &sx, int &sy, int cx, int cy, int rx, int ry) const {
        int u = (sx - cx) * 256 / rx, v = (sy - cy) * 256 / ry;
        if (magnitude(u) > 256 || magnitude(v) > 256 || u * u + v * v > 65536) {
            return;
        }
        sx = cx + ((u * cosine + v * sine) / 4096) * rx / 256;
        sy = cy + ((v * cosine - u * sine) / 4096) * ry / 256;
    }

    void vehicle(const lv_image_dsc_t &scene, unsigned char *out, int x, int y, int mask) const {
        int sx = x * 256 - dx * mask / 255, sy = y * 256 - dy * mask / 255;
        int u = sx * 720 / (256 * w), v = sy * 270 / (256 * h);
        if (u >= 323 && u <= 338 && v >= 98 && v <= 129) {
            wheel(sx, sy, 661 * w * 128 / 720, 227 * h * 128 / 270, 11 * w * 128 / 720,
                  13 * h * 256 / 270);
        }
        if (u >= 370 && u <= 379 && v >= 87 && v <= 111) {
            wheel(sx, sy, 749 * w * 128 / 720, 199 * h * 128 / 270, 3 * w * 256 / 720,
                  10 * h * 256 / 270);
        }
        // Projection and wheel centres stay in home coordinates. Only the
        // sampled pixels move back into the list's cropped backdrop.
        sample(scene, out, sx - pan * 256, sy + drop * 256);
        // Amber reflections travel across the shoulder and lower sill.
        int distance = magnitude(u + v / 3 + light - 478);
        if (u > 292 && u < 377 && distance < 38) {
            int strength = (38 - distance) * clampByte((u - 292) * 10) / 255 * mask / 255;
            int shoulder = clampByte(255 - magnitude(v - 91 + (u - 315) / 8) * 25);
            int sill = clampByte(255 - magnitude(v - 114 + (u - 340) / 3) * 41);
            out[2] = static_cast<unsigned char>(
                clampByte(out[2] + strength * (shoulder + 2 * sill) / 510));
            out[1] = static_cast<unsigned char>(clampByte(out[1] + strength * shoulder / 800));
        }
    }
};

// Protect the whole vehicle, including the dark underside and contact patch.
// Feather only on the road outside the silhouette.
void limits(int y, int &left, int &right) {
    static const int hull[][3] = {{50, 316, 316},  {57, 278, 345},  {70, 263, 356},
                                  {78, 242, 369},  {84, 237, 379},  {93, 232, 381},
                                  {113, 231, 381}, {119, 232, 358}, {124, 242, 342},
                                  {129, 296, 338}, {134, 323, 335}, {142, 329, 329}};
    for (unsigned i = 1; i < sizeof(hull) / sizeof(*hull); ++i) {
        auto a = hull[i - 1], b = hull[i];
        if (y <= b[0]) {
            left = a[1] + (y - a[0]) * (b[1] - a[1]) / (b[0] - a[0]);
            right = a[2] + (y - a[0]) * (b[2] - a[2]) / (b[0] - a[0]);
            return;
        }
    }
    left = right = 329;
}

// Perspective road plane. All marks and wet grain share the wheel odometer.
// Depth is in 1/4096 m, lateral offsets in 1/4096 of the camera height.
struct Road {
    int horizon, fade, dash, stud, along;
    Road(int v, uint32_t travel) {
        horizon = high(1, v - 44 * 256);
        uint32_t z = travel + static_cast<unsigned>(900 * 4096 * 256 / horizon);
        int d = magnitude(static_cast<int>(z & 65535u) - 32768);
        dash = clampByte((6800 - d) / 7);
        stud = clampByte((1050 - magnitude(static_cast<int>(z & 32767u) - 12288)) / 4);
        along = static_cast<int>((z >> 4) & 65535u);
        fade = clampByte(low((v - 52 * 256) / 21, (204 * 256 - v) / 20));
    }
    static int noise(int x, int z) {
        uint32_t n =
            static_cast<uint32_t>(x) * 0x9e3779b9u + static_cast<uint32_t>(z & 255) * 0x51ac37u;
        n = (n ^ (n >> 15)) * 0x7feb352du;
        return static_cast<int>(n >> 24) - 128;
    }

    void wet(unsigned char *dst, int x, int u, int mask, bool list) const {
        const int start = list ? ListPan + ListRoadLeft : 98;
        const int end = list ? ListPan + ListRoadEnd : 516;
        int edge = clampByte(low((x - start) * 5, (end - 1 - x) * 10));
        int opacity = (255 - mask) * fade / 255 * edge / 255;
        if (!opacity || u < 5250 || u > 36500) {
            return;
        }
        // Anisotropic texture elongated along the direction of travel.
        int row = along >> 8, k = along & 255;
        int side = u / 128, f = u % 128;
        int near = noise(side, row) * (128 - f) + noise(side + 1, row) * f;
        int far = noise(side, row + 1) * (128 - f) + noise(side + 1, row + 1) * f;
        int grain = (near * (256 - k) + far * k) / 32768;
        int lane = magnitude(u - 8550);
        int stripe = clampByte((218 - lane) * 4) * dash / 255;
        int lamp = low(magnitude(u - 6040), magnitude(u - 33700));
        int glow = clampByte(255 - lamp / 3) * stud / 255;
        int cat = clampByte((176 - lamp) * 3) * stud / 255;
        int paint = stripe * (168 + grain / 4) / 512;
        int contrast = grain * opacity / 255;
        for (int c = 0; c < 3; ++c) {
            int lit = paint + (c == 2 ? cat * 2 / 3 + glow / 4 : cat / 5 + glow / 17);
            int ink = dst[c] + contrast * (18 + low(dst[c], 105)) / 520 + lit * opacity / 255;
            dst[c] = static_cast<unsigned char>(clampByte(ink));
        }
    }
};

// Follow the two existing lamp clusters and their streaks in the wet road.
// Restrict highlights to red pixels so the body and tyres keep their shadows.
void brakeGlow(unsigned char *dst, int x, int y, int mask) {
    const int red = high(0, dst[2] - high(dst[0], dst[1]));
    if (y >= 74 && y <= 107) {
        const int left = magnitude(x - 243), right = magnitude(x - 296);
        const int distance = magnitude(y - 89) * 18 + low(left * 13, right * 7);
        const int halo = clampByte(255 - distance);
        const int core = low(190, red * 2) * halo / 255;
        dst[2] = static_cast<unsigned char>(clampByte(dst[2] + halo * halo / 675 + core));
        dst[1] = static_cast<unsigned char>(clampByte(dst[1] + core / 2));
        dst[0] = static_cast<unsigned char>(clampByte(dst[0] + core / 3));
    } else if (y >= 118 && y <= 200 && mask < 255) {
        int taper = low(y - 118, 200 - y);
        int falloff = low(magnitude(x - 244 + (y - 118) / 3), magnitude(x - 295 + (y - 118) / 4));
        int reflection = red * clampByte(255 - falloff * 9) / 255 * taper / 44;
        dst[2] = static_cast<unsigned char>(clampByte(dst[2] + reflection));
        dst[1] = static_cast<unsigned char>(clampByte(dst[1] + reflection / 10));
    }
}

const lv_image_dsc_t *roadImage(const lv_image_dsc_t &scene, const lv_area_t &area, uint32_t travel,
                                bool list, bool brake) {
    static OrbitLayer layer;
    static bool lit;
    static uint32_t previous;
    // Sampling needs a one-pixel border plus the camera's maximum travel.
    if (scene.header.w < 640 || scene.header.h < 240 || area.x1 < 12 || area.y1 < 5 ||
        area.x2 > static_cast<int>(scene.header.w) - 13 ||
        area.y2 > static_cast<int>(scene.header.h) - 6 || !layer.resize(scene, area)) {
        return NULL;
    }
    if (layer.valid && previous == travel && lit == brake) {
        return &layer.image;
    }
    previous = travel;
    lit = brake;
    layer.valid = true;
    const Camera cam(scene.header.w, scene.header.h, travel, list);
    const int first = area.x1 + cam.pan;
    const int dx = cam.dx * 720 / (cam.w * 256), dy = cam.dy * 270 / (cam.h * 256);
    for (int y = area.y1; y <= area.y2; ++y) {
        auto *dst = layer.buffer->data + (y - area.y1) * layer.image.header.stride;
        auto *src = scene.data + y * scene.header.stride + area.x1 * 4;
        int v = (2 * (y - cam.drop) + 1) * 135 * 256 / cam.h;
        int left, right;
        limits(v / 256, left, right);
        int vertical = clampByte(low(v - 51 * 256, 143 * 256 - v) / 8);
        Road road(v, travel);
        int step = (720 * 256 * 4096 / cam.w) * 128 / road.horizon;
        int lateral =
            ((600 * 256 - (2 * first + 1) * 360 * 256 / cam.w) * 4096 / road.horizon) * 128;
        for (int x = area.x1; x <= area.x2; ++x, dst += 4, src += 4, lateral -= step) {
            int u = (2 * (x + cam.pan) + 1) * 360 / cam.w;
            int mask = low(vertical, clampByte(255 - high(left - u, u - right) * 17));
            if (mask) {
                cam.vehicle(scene, dst, x + cam.pan, y - cam.drop, mask);
            } else {
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
            }
            dst[3] = 255;
            if (mask < 255) {
                road.wet(dst, u, lateral / 128, mask, list);
            }
            if (brake && u >= 190 && u <= 335) {
                brakeGlow(dst, u - dx, v / 256 - dy, mask);
            }
        }
    }
    return &layer.image;
}
} // namespace

bool drawRoad(lv_obj_t *screen, const lv_image_dsc_t &scene, const lv_area_t &region,
              const UiView &view) {
    const auto *image = roadImage(scene, region, view.orbitPhase, !view.appGrid, view.brakeLight);
    if (!image) {
        return true; // Keep the baked backdrop if the moving layer cannot be allocated.
    }
    auto *object = lv_image_create(screen);
    if (!object) {
        return false;
    }
    lv_image_set_src(object, image);
    lv_obj_set_pos(object, region.x1, region.y1);
    return true;
}
} // namespace gui
} // namespace nbt
