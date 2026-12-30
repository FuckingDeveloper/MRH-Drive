// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/telemetry.hpp"
#include <memory>
#include <string>

namespace preview {
struct Session;
// Optional Mac guest. Its service lifetime belongs to the preview, not a page.
struct Embedded {
    virtual ~Embedded() = default;
    virtual bool open(bool russian) = 0;
    virtual void stop() = 0;
    virtual void key(unsigned key, bool repeat) = 0;
    virtual void tap(int x, int y) = 0;
    virtual bool tick(Session &session, uint64_t now) = 0;
    bool visible = false, running = false, online = false, recording = false;
    unsigned buffered = 0, eventSamples = 0, remainingMs = 0;
    uint64_t sequence = 0;
    std::string lastEvent;
    int pid = 0;
};
std::shared_ptr<Embedded> makeGuest();
} // namespace preview
