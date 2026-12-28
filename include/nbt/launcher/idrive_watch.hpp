// SPDX-License-Identifier: MPL-2.0
/* --watch-idrive: beside iDrive from its start until the start is proven, notes a crash or a
 * hang of iDrive before its watchdog restarts the unit (nbt/storage/start_guard.hpp). */
#ifndef NBT_LAUNCHER_IDRIVE_WATCH_HPP
#define NBT_LAUNCHER_IDRIVE_WATCH_HPP

#include <stdint.h>
#include <sys/types.h>

namespace nbt {
namespace launcher {

/* The watchdog acts about 10 s after iDrive's last sign of life. A unit that switches off
 * takes this process with it well within kGoneMs. */
static const unsigned kGoneMs = 3000, kSilentMs = 5000, kLookMs = 500;

struct WatchOps {
    bool (*alive)(void *ctx, pid_t pid);
    uint64_t (*nowMs)(void *ctx);
    void (*sleepMs)(void *ctx, unsigned ms);
    void *ctx;
};

/* Returns when the start is proven or forgotten, a crash is noted, or the time is over. */
int watchIdrive(const char *folder, const char *beat, const WatchOps &ops);
/* The car's. `root`: the manager's. */
int watchIdriveMain(const char *root);

} // namespace launcher
} // namespace nbt

#endif
