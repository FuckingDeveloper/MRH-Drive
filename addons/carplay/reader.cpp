// SPDX-License-Identifier: MPL-2.0
// Optional CPA process addon. Use the vendor ABI, not a local layout of cpa_route.
#include "cpa_addon.h"
#include "nbt/navigation/guidance.hpp"

namespace {
using namespace nbt::navigation;
static_assert(CPA_ADDON_ABI == 1, "check the new CPA ABI before rebuilding");
int run(const cpa_host *host) {
    if (!host || host->abi != CPA_ADDON_ABI || !host->running || !host->carplay || !host->route ||
        !host->now_ms || !host->sleep_ms) {
        return 1;
    }
    Publisher publisher;
    while (host->running()) {
        Maneuver m = {};
        m.connected = host->carplay() != 0;
        cpa_route route = {};
        if (m.connected && host->route(&route) == 1 && route.valid == 1) {
            m.valid = true;
            m.route = route.route_state;
            m.index = route.maneuver_index;
            m.type = route.maneuver_type;
            m.metres = route.distance_m;
            m.side = route.driving_side;
            m.junction = route.junction_type;
            m.distanceText = route.distance_text[0] != 0;
            static_assert(sizeof(route.road) == sizeof(m.road), "unexpected CPA road field");
            memcpy(m.road, route.road, sizeof(m.road));
        }
        const uint64_t now = host->now_ms();
        if (!now || !publish(publisher.update(m, now))) {
            return 1;
        }
        host->sleep_ms(250);
    }
    // Never signal release just because our process is stopping. CPA may still own KOMBI.
    return 0;
}
} // namespace
extern "C" const cpa_addon *cpa_addon_entry(void) {
    static const cpa_addon addon = {CPA_ADDON_ABI, "manager-guidance", "0.1.0", run, NULL};
    return &addon;
}
