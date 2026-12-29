// SPDX-License-Identifier: MPL-2.0
// Exercise the exported entry point with the real vendor header and a synthetic host.
#include "cpa_addon.h"
#include "nbt/navigation/guidance.hpp"
#include <assert.h>
#include <stdio.h>
extern "C" const cpa_addon *cpa_addon_entry(void);
namespace {
using namespace nbt::navigation;
unsigned step;
Record received;
unsigned writes;
bool fail;
uint64_t clockMs() {
    return 10000u + step * 250u;
}
int route(cpa_route *r) {
    assert(step < 6);
    r->valid = step != 4;
    r->route_state = step == 3 ? 5 : 1;
    r->maneuver_type = step == 0 ? 1 : 2;
    r->distance_m = step == 2 ? 80 : 270;
    strcpy(r->road, "Тверская");
    return step == 5 ? 0 : 1;
}
void sleepMs(uint32_t duration) {
    assert(duration == 250 && writes == step + 1);
    Guidance g;
    assert(g.receive(received, clockMs()));
    const auto b = nbt_hud_make(NBT_HUD_TURN, clockMs(), 10, Straight);
    const auto result = g.select(b, true, clockMs());
    assert(result.output.kind == (step < 6 ? NBT_HUD_YIELD : NBT_HUD_TURN));
    if (step < 3) {
        assert(result.shown.detail == (step == 0 ? Left : Right));
        assert(nbt_hud_number(result.shown) == (step == 2 ? 80u : 270u));
        assert(!strcmp(result.shown.label, "Тверская"));
    } else if (step < 6) {
        assert(result.state == (step == 3 ? State::Rerouting : State::Idle));
        assert(result.shown.kind == NBT_HUD_CLEAR);
    } else {
        assert(result.source == Source::Bridge);
    }
    ++step;
}
} // namespace
bool nbt::navigation::publish(const Record &r, const char *path) {
    assert(!strcmp(path, kPath));
    received = r;
    ++writes;
    return !fail;
}
int main() {
    const auto *addon = cpa_addon_entry();
    assert(addon && addon->abi == CPA_ADDON_ABI && !addon->junction);
    assert(!strcmp(addon->name, "manager-guidance"));
    cpa_host host = {};
    assert(addon->main(nullptr) && addon->main(&host));
    host.running = []() -> int { return step < 7; };
    host.carplay = []() -> int { return step < 6; };
    host.now_ms = clockMs;
    host.sleep_ms = sleepMs;
    host.route = route;
    assert(addon->main(&host));
    host.abi = CPA_ADDON_ABI;
    assert(!addon->main(&host) && step == 7 && writes == 7);
    fail = true;
    step = 0;
    assert(addon->main(&host) && writes == 8);
    puts("CPA addon ABI, read, reroute, cancellation, disconnect and I/O failure: OK");
}
