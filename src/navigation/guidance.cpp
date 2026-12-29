// SPDX-License-Identifier: MPL-2.0
#include "nbt/navigation/guidance.hpp"

namespace nbt {
namespace navigation {
namespace {
uint64_t get(const uint8_t (&bytes)[8]) {
    uint64_t v = 0;
    for (unsigned i = 8; i; --i) {
        v = (v << 8) | bytes[i - 1];
    }
    return v;
}
void put(uint8_t (&bytes)[8], uint64_t value) {
    for (unsigned i = 0; i < 8; i++) {
        bytes[i] = static_cast<uint8_t>(value);
        value >>= 8;
    }
}
// Semantic translation, never a cast. See docs/navigation-core.md for pinned sources.
uint8_t turn(const Maneuver &m) {
    if (m.junction != 0 || (m.side != 0 && m.side != 1)) {
        return 0;
    }
    switch (m.type) {
    case 1:
    case 20:
        return Left;
    case 2:
    case 21:
        return Right;
    case 4:
    case 18:
    case 26:
        return m.side ? UTurnRight : UTurnLeft;
    case 10:
    case 12:
    case 24:
    case 25:
    case 27:
        return Destination;
    case 13:
        return KeepLeft;
    case 14:
        return KeepRight;
    case 22:
        return ExitLeft;
    case 23:
        return ExitRight;
    case 47:
        return SharpLeft;
    case 48:
        return SharpRight;
    case 49:
        return SlightLeft;
    case 50:
        return SlightRight;
    case 51:
        return Straight;
    case 52:
        return ForkLeft;
    case 53:
        return ForkRight;
    default:
        return 0; // includes a missing maneuver (zero-filled in some CPA records)
    }
}
State normalize(const Maneuver &m, nbt_hud_frame &frame) {
    if (!m.connected || !m.valid || m.route == 0) {
        return State::Idle;
    }
    if (m.route == 2) {
        return State::Arrived;
    }
    if (m.route == 5) {
        return State::Rerouting;
    }
    const uint8_t detail = turn(m);
    if (m.route != 1 || !detail || m.metres > 999999 || (!m.metres && !m.distanceText)) {
        return State::Unknown;
    }
    frame = nbt_hud_make(NBT_HUD_TURN, 0, m.metres, detail);
    size_t n = 0;
    while (n < sizeof(m.road) && m.road[n]) {
        ++n;
    }
    if (n < sizeof(m.road) && nbt_hud_label(m.road, n)) {
        if (n >= sizeof(frame.label)) {
            n = sizeof(frame.label) - 1;
            while (n && (static_cast<unsigned char>(m.road[n]) & 192) == 128) {
                --n;
            }
        }
        memcpy(frame.label, m.road, n);
    }
    return State::Guiding;
}
} // namespace

Record Publisher::update(const Maneuver &m, uint64_t now) {
    Record r = {};
    r.version = 1;
    r.connected = m.connected;
    r.frame = nbt_hud_make(NBT_HUD_CLEAR, 0);
    r.state = static_cast<uint8_t>(normalize(m, r.frame));
    put(r.generation, last_.version ? get(last_.generation) : now);
    put(r.beat, now);
    // A successful poll is not a new maneuver. Never keep a stuck instruction alive.
    put(r.frame.time, nbt_hud_time(last_.frame));
    if (!last_.version || m.index != index_ || r.connected != last_.connected ||
        r.state != last_.state || memcmp(&r.frame, &last_.frame, sizeof(r.frame))) {
        put(r.frame.time, now);
    }
    last_ = r;
    index_ = m.index;
    return r;
}

bool Guidance::receive(const Record &r, uint64_t now) {
    const uint64_t generation = get(r.generation), beat = get(r.beat), at = nbt_hud_time(r.frame);
    const uint64_t prior = get(last_.beat);
    const State state = static_cast<State>(r.state);
    fault_ = true;
    if (r.version != 1 || r.connected > 1 || r.reserved ||
        r.state > static_cast<uint8_t>(State::Unknown) || (!r.connected && state != State::Idle) ||
        !generation || generation > at || at > beat || beat > now ||
        (r.connected && now - beat > 1200) ||
        r.frame.kind != (state == State::Guiding ? NBT_HUD_TURN : NBT_HUD_CLEAR) ||
        !nbt_hud_valid(r.frame, at)) {
        return false;
    }
    if (last_.version) {
        if (generation < get(last_.generation) || beat < prior || at < nbt_hud_time(last_.frame)) {
            return false;
        }
        if (beat == prior && memcmp(&last_, &r, sizeof(r))) {
            return false;
        }
        if (generation == get(last_.generation) && at == nbt_hud_time(last_.frame) &&
            (r.state != last_.state || r.connected != last_.connected ||
             memcmp(&r.frame, &last_.frame, sizeof(r.frame)))) {
            return false;
        }
    }
    last_ = r;
    fault_ = false;
    return true;
}

Result Guidance::select(const nbt_hud_frame &bridge, bool factoryIdle, uint64_t now) const {
    const auto none = nbt_hud_make(NBT_HUD_CLEAR, now);
    const auto yield = nbt_hud_make(NBT_HUD_YIELD, now);
    if (!factoryIdle) {
        return {Source::None, State::Factory, none, yield};
    }
    if (bridge.kind == NBT_HUD_YIELD || !nbt_hud_valid(bridge, now)) {
        return {Source::None, State::External, none, yield};
    }
    const uint64_t beat = get(last_.beat);
    if (fault_ || (last_.connected && (now < beat || now - beat > 1200))) {
        return {Source::None, State::Stale, none, yield};
    }
    if (last_.connected) {
        const State state = static_cast<State>(last_.state);
        if (state == State::Guiding && !nbt_hud_valid(last_.frame, now)) {
            return {Source::CarPlay, State::Stale, none, yield};
        }
        // CPA owns its output through clusterhud. Never send or clear its field.
        return {Source::CarPlay, state, last_.frame, yield};
    }
    if (bridge.kind == NBT_HUD_TURN) {
        return {Source::Bridge, State::Guiding, bridge, bridge};
    }
    return {Source::None, State::Idle, none, bridge};
}
} // namespace navigation
} // namespace nbt
