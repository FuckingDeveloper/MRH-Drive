// SPDX-License-Identifier: MPL-2.0
#include "nbt/launcher/idrive_watch.hpp"

#include "nbt/fs.h"
#include "nbt/launcher/hmi_restart.hpp"
#include "nbt/log.h"
#include "nbt/storage/start_guard.hpp"
#include "nbt/storage/unit_storage.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace nbt {
namespace launcher {

int watchIdrive(const char *folder, const char *beat, const WatchOps &ops) {
    storage::StartRecord watched, now;
    if (!storage::guardRead(folder, watched) || !storage::guardAllows(watched)) {
        return 0;
    }
    const uint64_t until = ops.nowMs(ops.ctx) + storage::kStartProvenMs + 10000u;
    uint64_t goneSince = 0;
    bool noted = false;
    for (uint64_t at = ops.nowMs(ops.ctx); at < until; at = ops.nowMs(ops.ctx)) {
        if (!storage::guardRead(folder, now) || now.start != watched.start) {
            return 0; // proven, installed again, or another start's
        }
        if (!ops.alive(ops.ctx, watched.idrive)) {
            goneSince = goneSince ? goneSince : at;
            if (at - goneSince >= kGoneMs) {
                nbt_logf("iDrive ended by itself soon after its start: noted");
                return noted || storage::guardNoteCrash(folder, watched.start) ? 0 : 1;
            }
        } else {
            const uint64_t last = storage::guardBeatRead(beat);
            const bool silent = last && at > last && at - last >= kSilentMs;
            if (silent && !noted) {
                nbt_logf("iDrive does not answer soon after its start: noted");
                noted = storage::guardNoteCrash(folder, watched.start);
            } else if (!silent && noted) {
                nbt_logf("iDrive answers again");
                storage::guardTakeBack(folder);
                noted = false;
            }
        }
        ops.sleepMs(ops.ctx, kLookMs);
    }
    return 0;
}

int watchIdriveMain(const char *root) {
    char folder[NBT_PATH_MAX];
    if (snprintf(folder, sizeof(folder), "%s/state/manager", root) >=
        static_cast<int>(sizeof(folder))) {
        return 1;
    }
    const char *beat = storage::kGuardBeat;
#ifdef NBT_TESTING
    if (getenv("NBT_TEST_PLUGIN_BEAT")) {
        beat = getenv("NBT_TEST_PLUGIN_BEAT");
    }
#endif
    nbt_fs fs;
    char error[160];
    if (!nbt_fs_init(&fs, root, error, sizeof(error))) {
        (void)nbt_log_open(&fs, "launcher");
    }
    const HmiRestartOps car = carRestartOps();
    const WatchOps ops = {car.alive, car.nowMs, car.sleepMs, NULL};
    return watchIdrive(folder, beat, ops);
}

} // namespace launcher
} // namespace nbt
