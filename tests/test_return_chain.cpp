// SPDX-License-Identifier: MPL-2.0
/* A call handled with the controller, from the controller's messages to the
 * application coming back: the real capture shim (preloaded, as in iDrive)
 * classes each key that reaches iDrive, its diagnostic ring carries it, the
 * plugin's reader (plugin/capture_diag.hpp) keeps what counts and
 * gui::AppReturn decides. 0.55.0 to 0.57.1: any such key kept the application
 * away for good. Run by tests/test_capture_shim.py with the active shim. */
#include "../plugin/capture_diag.hpp"
#include "nbt/capture/control.h"
#include "nbt/gui/app_return.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern "C" void DSIClientDataResponse(void *client, void *stream);
extern "C" uint32_t nbt_fake_dsi_base_count(void);

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition);          \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

using nbt::gui::AppReturn;
using nbt::gui::ReturnKind;

namespace {

const char *controlPath, *livePath, *clockPath, *diagPath;
unsigned char client[0xE0];
uint64_t clockMs = 0;
nbt::plugin::CaptureDiagLogState keys; // as the plugin's: zero-initialized
uint32_t cursor = 0;

void at(uint64_t ms) {
    FILE *file = fopen(clockPath, "w");
    CHECK(file && fprintf(file, "%llu\n", static_cast<unsigned long long>(ms)) > 0);
    CHECK(fclose(file) == 0);
    clockMs = ms;
    file = fopen(livePath, "w"); // the GUI's heartbeat: it runs throughout
    CHECK(file && fprintf(file, "%ld %llu\n", static_cast<long>(getpid()),
                          static_cast<unsigned long long>(ms)) > 0);
    CHECK(fclose(file) == 0);
}

/* The manager's GUI captures (its window or an application's on the panel) or not. */
void capture(bool on, uint64_t generation) {
    nbt_capture_control control;
    nbt_capture_control_init(&control, getpid(), 11u, generation, NULL);
    control.state = on ? NBT_CAPTURE_ON : NBT_CAPTURE_OFF;
    CHECK(nbt_capture_control_write(controlPath, &control) == 0);
}

/* One status message of the controller on its way to iDrive; whether iDrive got it. */
bool message(unsigned instance, unsigned function, const unsigned char *data, unsigned size) {
    unsigned char bytes[64];
    memset(bytes, 0, sizeof(bytes));
    bytes[8] = 0x01;
    bytes[11] = 0x80; // DSI information 0x80000001
    unsigned char *most = bytes + 16;
    most[4] = 2;
    most[8] = 1;
    most[16] = 0xE5;
    most[17] = static_cast<unsigned char>(instance);
    most[18] = static_cast<unsigned char>(function);
    most[19] = static_cast<unsigned char>(function >> 8);
    most[20] = 0x0C;
    most[28] = static_cast<unsigned char>(size);
    memcpy(most + 32, data, size);
    nbt_dsi_c_stream stream;
    memset(&stream, 0, sizeof(stream));
    stream.capacity = sizeof(bytes);
    stream.populated = 48 + size;
    stream.buffer = bytes;
    const uint32_t before = nbt_fake_dsi_base_count();
    DSIClientDataResponse(client, &stream);
    return nbt_fake_dsi_base_count() != before;
}

/* The older controller's knob pushed and let go (0xC20, cluster 0x1E). */
bool push() {
    const unsigned char down[7] = {0, 0, 0, 1, 0, 0x1E, 1}, up[7] = {0, 0, 0, 0, 0, 0x1E, 1};
    const bool got = message(0x01, 0x0C20, down, 7);
    return message(0x01, 0x0C20, up, 7) && got;
}
/* A hard key of the knob pressed and let go (0xC47): slot 0 MENU, 1 BACK. */
bool hardKey(unsigned slot) {
    unsigned char state[7] = {0, 0, 0, 0, 0, 0, 0};
    state[slot] = 1;
    const bool got = message(0x03, 0x0C47, state, 7);
    state[slot] = 0;
    return message(0x03, 0x0C47, state, 7) && got;
}
bool tilt() { // the older controller's knob tilted up (cluster 0x1D)
    const unsigned char down[7] = {0, 0, 0, 1, 1, 0x1D, 0}, up[7] = {0, 0, 0, 0, 0, 0x1D, 0};
    const bool got = message(0x01, 0x0C20, down, 7);
    return message(0x01, 0x0C20, up, 7) && got;
}

/* The plugin's poll: the shim's ring read (pollCaptureDiag's reader on the
 * test's file), then the tracker with what the plugin passes it (plugin.cpp). */
ReturnKind poll(AppReturn &tracker, uint64_t now, bool busy) {
    nbt_capture_diag_shm ring;
    CHECK(nbt_capture_diag_read(diagPath, &ring) == 0);
    uint32_t missed = 0;
    nbt_capture_diag_drain(&ring, &cursor, &missed, &nbt::plugin::captureDiagEvent, &keys);
    CHECK(missed == 0);
    at(now);
    return tracker.poll(now, busy, false, false, keys.modeMs, 0, keys.maybeMs);
}

/* `held`: the application holds iDrive itself (Android Auto), so the manager
 * never captures and its own pushes reach iDrive; else the manager shows it and
 * captures until iDrive takes the screen. `menu`: the driver presses MENU
 * during the call. `base`: the clock at the start. Returns how it comes back. */
ReturnKind call(bool held, bool menu, uint64_t base, uint64_t generation) {
    AppReturn tracker;
    tracker.reset();
    at(base);
    capture(!held, generation);
    at(base + 200);
    CHECK(push() == held); // in the application: iDrive gets it only without capture
    CHECK(poll(tracker, base + 1000, false) == nbt::gui::ReturnNone);
    // A push in the application a second before the call screen.
    at(base + 9000);
    CHECK(push() == held);
    CHECK(poll(tracker, base + 9100, false) == nbt::gui::ReturnNone);
    // iDrive's call screen takes the panel: capture off, the application left.
    at(base + 10000);
    capture(false, generation);
    tracker.left(held ? "android-auto" : "gauges",
                 held ? nbt::gui::ReturnHeld : nbt::gui::ReturnShown, nbt::gui::ReturnForCar,
                 base + 10000);
    CHECK(poll(tracker, base + 10500, true) == nbt::gui::ReturnNone); // the call's state
    at(base + 12000);
    CHECK(push()); // accepted with the knob
    CHECK(poll(tracker, base + 12500, true) == nbt::gui::ReturnNone);
    at(base + 15000);
    CHECK(tilt() && hardKey(1)); // moved about and BACK on the call screen
    if (menu) {
        CHECK(hardKey(0));
    }
    CHECK(poll(tracker, base + 15500, true) == nbt::gui::ReturnNone);
    at(base + 19800);
    CHECK(push()); // ended with the knob
    CHECK(poll(tracker, base + 20000, true) == nbt::gui::ReturnNone);
    CHECK(poll(tracker, base + 20500, false) == nbt::gui::ReturnNone);
    return poll(tracker, base + 21600, false);
}

} // namespace

int main() {
    controlPath = getenv("NBT_TEST_CAPTURE_CONTROL");
    livePath = getenv("NBT_TEST_GUI_LIVENESS");
    clockPath = getenv("NBT_TEST_CAPTURE_CLOCK_FILE");
    diagPath = getenv("NBT_TEST_CAPTURE_DIAG");
    if (!controlPath || !livePath || !clockPath || !diagPath) {
        return 2;
    }
    memcpy(client + 0x20, "MOSTSubSystem.DSYSMOSTServer", 29);
    CHECK(call(false, false, 100000, 2) == nbt::gui::ReturnShown); // Gauges is back
    CHECK(keys.keyMs == 119800 && !keys.modeMs && !keys.maybeMs);  // keys seen, none a choice
    CHECK(call(true, false, 200000, 3) == nbt::gui::ReturnHeld);   // Android Auto is back
    CHECK(!keys.modeMs);
    // MENU during the call: the driver went elsewhere, nothing comes back.
    CHECK(call(false, true, 300000, 4) == nbt::gui::ReturnNone && keys.modeMs == 315000);
    CHECK(call(true, true, 400000, 5) == nbt::gui::ReturnNone && keys.modeMs == 415000);
    puts("return-chain-test: OK");
    return 0;
}
