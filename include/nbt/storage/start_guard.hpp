// SPDX-License-Identifier: MPL-2.0
/* NBT EVO: the plugin's guard over iDrive's starts (docs/hmi-restart.md, "When iDrive ends").
 * iDrive's watchdog restarts the whole unit about 10 s after iDrive crashed or hangs, so a
 * plugin that ends iDrive would restart it for ever. The plugin records each start; it is
 * proven after kStartProvenMs. A launcher beside iDrive (nbt/launcher/idrive_watch.hpp) notes
 * a crash or a hang before the watchdog acts. After two of them in a row iDrive starts once
 * without the plugin's work, the next start tries it again, and if that one crashes too the
 * plugin stays off until the manager is installed or updated.
 * A start cut short with nothing noted is nearly always the ignition; ten in a row still give
 * one start without the plugin, for a crash that could not be noted.
 * STL-free: the plugin has it too. */
#ifndef NBT_STORAGE_START_GUARD_HPP
#define NBT_STORAGE_START_GUARD_HPP

#include <stdint.h>
#include <sys/types.h>

namespace nbt {
namespace storage {

static const char kGuardFolder[] = "/var/opt/nbt-manager/state/manager";
/* The plugin's last poll, in monotonic ms, while its start is not proven. */
static const char kGuardBeat[] = "/dev/shmem/nbt-manager.plugin-beat";

enum GuardStage {
    GuardNormal,  /* the plugin works */
    GuardPassive, /* this start goes without it */
    GuardTrying,  /* it works again after crashes: one more ends it */
    GuardOff,     /* never, until the manager is installed or updated */
};
enum StartEnd { EndUnknown, EndCrashed };

struct StartRecord {
    GuardStage stage;
    unsigned points;  /* of the starts in a row not proven */
    unsigned crashes; /* those of them that crashed */
    unsigned start;   /* which start, so that a note is never taken for another's */
    pid_t idrive;
};

static const unsigned kGuardLimit = 10, kCrashPoints = 5;

/* The next start's record from the last one's, which was not proven; NULL: it was. */
StartRecord guardNext(const StartRecord *last, StartEnd end);
inline bool guardAllows(const StartRecord &record) {
    return record.stage == GuardNormal || record.stage == GuardTrying;
}

/* `folder`: kGuardFolder. A record that is absent or unreadable is none. */
bool guardRead(const char *folder, StartRecord &record);
/* The plugin, as iDrive creates it: whether it may work this time. On a start without it the
 * capture shim's file goes too, so that the next start is iDrive's own but for the plugin. */
bool guardBegin(const char *folder, pid_t idrive, StartRecord &record);
/* The start is proven, or the manager is installed again: forget them all. */
void guardClear(const char *folder);
/* The launcher beside iDrive: this start crashed; or it did not after all. */
bool guardNoteCrash(const char *folder, unsigned start);
void guardTakeBack(const char *folder);

void guardBeat(const char *path, uint64_t nowMs);
uint64_t guardBeatRead(const char *path); /* 0: none yet */

} // namespace storage
} // namespace nbt

#endif
