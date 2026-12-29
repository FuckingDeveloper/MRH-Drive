// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/hud_wire.h"

namespace nbt {
namespace navigation {
// Normalized turn numbers follow nbt::app::Hud::Turn (SDK 1e487b93).
enum Turn {
    Straight = 2,
    KeepLeft = 3,
    KeepRight = 4,
    SlightLeft = 5,
    SlightRight = 6,
    Left = 7,
    Right = 8,
    SharpLeft = 9,
    SharpRight = 10,
    UTurnLeft = 11,
    UTurnRight = 12,
    ExitLeft = 21,
    ExitRight = 22,
    ForkLeft = 25,
    ForkRight = 26,
    Destination = 39
};
enum class State : uint8_t { Idle, Guiding, Rerouting, Arrived, Unknown, Stale, Factory, External };
enum class Source : uint8_t { None, CarPlay, Bridge };
struct Result {
    Source source;
    State state;
    nbt_hud_frame shown;  // what a read-only consumer can display
    nbt_hud_frame output; // the only command Manager may pass to its driver
};

// Fixed-size byte fields, no native padding, addresses or vehicle identifiers.
// generation = process start, revision = last change, beat = producer liveness.
// All three are monotonic milliseconds on the head unit, little endian.
struct Record {
    uint8_t version, connected, state, reserved;
    uint8_t generation[8], beat[8];
    nbt_hud_frame frame; // time carries the revision, even on a clear
};
static_assert(sizeof(Record) == 133, "navigation record size");

struct Maneuver {
    bool connected, valid;
    int route, type, side, junction;
    uint32_t metres, index;
    bool distanceText;
    char road[128];
};
class Publisher {
    Record last_;
    uint32_t index_;

public:
    Publisher() : last_(), index_(0) {
    }
    Record update(const Maneuver &m, uint64_t now);
};

class Guidance {
    Record last_;
    bool fault_;

public:
    Guidance() : last_(), fault_(false) {
    }
    bool receive(const Record &record, uint64_t now);
    void unavailable() {
        fault_ = true;
    }
    Result select(const nbt_hud_frame &bridge, bool factoryIdle, uint64_t now) const;
};
const char kPath[] = "/dev/shmem/nbt-manager-carplay-v1";
bool publish(const Record &record, const char *path = kPath);
void poll(Guidance &guidance, uint64_t now, const char *path = kPath);
} // namespace navigation
} // namespace nbt
